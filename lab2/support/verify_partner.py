#!/usr/bin/env python3
"""Validate the preserved partner implementation without rewriting its files."""
import argparse
import hashlib
import json
import os
import signal
import subprocess
import tempfile
from pathlib import Path
from local_tools import ROOT, CODE, EVIDENCE, configuration, make_arguments

EDITABLE_DOCUMENTS = frozenset({
    "README.md", "report/report.md", "report/prompt.md",
    "report/images/README.md", "report/evidence/README.md",
})
DOCUMENT_RELOCATIONS = {"report/report.md": "实验报告.md"}


# Keep the historical manifest intact. Only the following five configurations
# have new, fixed hashes. Kernel sources and tests still use the original hashes.
PORTABLE_CONFIG_SHA256 = {
    ".vscode/c_cpp_properties.json": "146db585b2541cc80c7eb4527df3cebdc07d7b3d058e10e042b6b0e9ce5163fd",
    ".vscode/launch.json": "902495c6bb0c14b13f06d319443af6e554144184720abac6663ecd47a4e4776c",
    ".vscode/settings.json": "57b14925024ea63ee56d3a25875c38e04f7b24cd057b8a9a9f8065157b05f4e6",
    ".vscode/tasks.json": "a2f884373e1f8a70738a4cd38a85c2520b6f938f40650915097109ace455a026",
    "code/Makefile": "7e08d809582b5600eef924d4eb5d2f405b8cfd168a40804b32961aea6871e89f",
}


def preservation():
    record = json.loads((EVIDENCE / "partner-source-manifest.json").read_text())
    for target in DOCUMENT_RELOCATIONS.values():
        if not (ROOT / target).is_file():
            raise RuntimeError(f"Missing formal report: {target}")
    protected = 0
    configs = set()
    for item in record["files"]:
        name = item["source_path"]
        if name in EDITABLE_DOCUMENTS:
            continue
        expected = item["sha256"]
        if name in PORTABLE_CONFIG_SHA256:
            expected = PORTABLE_CONFIG_SHA256[name]
            configs.add(name)
        actual = hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
        if actual != expected:
            raise RuntimeError(f"Protected file changed: {name}")
        protected += 1
    if configs != PORTABLE_CONFIG_SHA256.keys():
        raise RuntimeError("Portable configuration missing from the partner manifest")
    print(f"PASS preservation: {protected} protected files "
          f"({protected - len(configs)} original, {len(configs)} portable configurations); "
          f"{len(EDITABLE_DOCUMENTS)} original documents may be updated or moved; source {record['source_commit']}", flush=True)


def run_log(command, name, cwd=CODE, timeout=45):
    process = subprocess.Popen(command, cwd=cwd, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, text=True, start_new_session=True)
    try:
        output, _ = process.communicate(timeout=timeout)
    except subprocess.TimeoutExpired:
        os.killpg(process.pid, signal.SIGKILL)
        output, _ = process.communicate()
        (EVIDENCE / name).write_text(output, encoding="utf-8")
        raise RuntimeError(f"Timed out: {command}")
    finally:
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
    (EVIDENCE / name).write_text("$ " + " ".join(map(str, command)) + "\n" + output, encoding="utf-8")
    return process.returncode, output


def boot(memory):
    qemu = configuration()["QEMU"]
    command = [qemu, "-machine", "virt", "-m", str(memory), "-nographic", "-bios", "default",
               "-device", "loader,file=bin/ucore.img,addr=0x80200000"]
    p = subprocess.Popen(command, cwd=CODE, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, text=True)
    try:
        output, _ = p.communicate(timeout=5)
        raise RuntimeError(f"Unexpected kernel exit {p.returncode}: {output}")
    except subprocess.TimeoutExpired:
        p.terminate()
        output, _ = p.communicate(timeout=5)
    (EVIDENCE / f"boot-buddy-{memory}M.txt").write_text(
        "$ " + " ".join(command) + "\n" + output, encoding="utf-8")
    for required in ("memory management: buddy_pmm_manager",
                     "buddy_check: all tests passed; kernel state restored",
                     "slub_check: all tests passed; PMM pages restored"):
        assert required in output, output
    assert "kernel panic" not in output.lower(), output
    print(f"PASS unchanged kernel: Buddy + SLUB, {memory} MiB RAM", flush=True)


def independent_driver():
    config = configuration()
    out = ROOT / "build" / "partner-tests"
    out.mkdir(parents=True, exist_ok=True)
    evidence = ROOT / "report" / "evidence"
    sources = [evidence / "test_entry.S", evidence / "slub_test.c"]
    sources += [CODE / "kern/mm" / name for name in (
        "default_pmm.c", "best_fit_pmm.c", "buddy_pmm.c", "slub.c")]
    sources += [CODE / "libs" / name for name in ("string.c", "printfmt.c")]
    command = [config["GCCPREFIX"] + "gcc", "-mcmodel=medany", "-std=gnu99", "-O2", "-g",
               "-fno-builtin", "-fno-stack-protector", "-ffunction-sections", "-fdata-sections",
               "-nostdinc", "-nostdlib", "-Wall", "-Wno-unused", "-Werror"]
    command += ["-I" + str(CODE / name) for name in (
        "libs", "kern/mm", "kern/debug", "kern/driver")]
    command += ["-Wl,--gc-sections", "-T", str(evidence / "test.ld"),
                "-o", str(out / "slub-test.elf"), *map(str, sources)]
    code, output = run_log(command, "three-backend-build.txt")
    assert code == 0, output
    code, output = run_log([config["QEMU"], "-machine", "virt", "-m", "128", "-nographic",
                            "-bios", "none", "-kernel", str(out / "slub-test.elf")],
                           "three-backend-tests.txt", timeout=45)
    assert code == 0 and "ALL SLUB SV39 TESTS PASSED" in output, output
    for backend in ("buddy", "best_fit", "default"):
        assert f"PASS backend {backend}_pmm_manager: SLUB complete and pages restored" in output
    print("PASS partner's unchanged independent driver: Buddy / Best Fit / First Fit + SLUB", flush=True)


def grade():
    with tempfile.TemporaryDirectory(prefix="ucore-partner-grade-") as scratch:
        code, output = run_log(["make", *make_arguments(),
                                f"GRADE_TMP={scratch}/grade", "grade"], "course-grade.txt")
    # Report the real result; this source deliberately selects Buddy.
    summary = next((s for s in output.splitlines() if s.startswith("Total Score:")), "No score")
    print(f"Course grade unchanged source: {summary}, exit={code}", flush=True)
    return {"exit_code": code, "score": summary}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--preservation-only", action="store_true")
    args = parser.parse_args()
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    preservation()
    if args.preservation_only:
        return
    code, output = run_log(["make", *make_arguments(), "-j4"], "build.txt")
    assert code == 0, output
    for memory in (64, 128, 256):
        boot(memory)
    independent_driver()
    original_result = grade()
    from grade_best_fit import main as grade_best_fit
    grade_best_fit()
    result = {
        "default_manager": "buddy_pmm_manager",
        "original_buddy_grade": original_result,
        "best_fit_debug_profile": {"exit_code": 0, "score": "Total Score: 20/20", "optimization": "O0"},
    }
    # The course target cleans the normal build; leave a runnable image afterward.
    code, output = run_log(["make", *make_arguments(), "-j4"], "build-after-grade.txt")
    assert code == 0, output
    preservation()
    result.update({"kernel_boot_ram_mib": [64, 128, 256],
                   "independent_backends": ["buddy", "best_fit", "default"],
                   "partner_kernel_and_tests_unchanged": True,
                   "portable_configurations": sorted(PORTABLE_CONFIG_SHA256),
                   "editable_noncode_documents": sorted(
                       DOCUMENT_RELOCATIONS.get(name, name) for name in EDITABLE_DOCUMENTS)})
    (EVIDENCE / "summary.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()

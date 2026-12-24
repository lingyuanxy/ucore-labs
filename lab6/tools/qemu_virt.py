"""Use the virt machine's firmware handoff for a raw RISC-V kernel on QEMU 10+."""
import os
import sys

argv = sys.argv[1:]
for i in range(1, len(argv) - 1):
    if argv[i:i + 2] == ["-device", "loader,file=bin/ucore.img,addr=0x80200000"]:
        argv[i:i + 2] = ["-kernel", "bin/ucore.img"]
        break
os.execvp(argv[0], argv)

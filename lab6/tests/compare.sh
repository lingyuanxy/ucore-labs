#!/bin/sh
# WSL/Linux. Use a disposable copy to preserve the original workload and build.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
tar --exclude=bin --exclude=obj -cf - . | tar -C "$tmp" -xf -
cd "$tmp"
run() {
    timeout 60 make -s -j4 "$@" > run.txt || { cat run.txt; exit 1; }
    grep -E 'sched class:|dispatches:|case [12] |passed\.|main: pid|sched result:|memory pass|panic at' run.txt
    grep -q 'init check memory pass' run.txt
}
run CHECK=1 run-nox-hello
grep -q 'Scheduling comparisons passed' run.txt
for policy in rr stride cfs; do
    run SCHED="$policy" qemu
done
for policy in fifo sjf; do
    run SCHED="$policy" run-nox-exit
done
sed 's/^#define MAX_TIME  *2000$/#define MAX_TIME  15000/' user/priority.c > user/longpriority.c
grep -q '^#define MAX_TIME  15000' user/longpriority.c
run SCHED=stride run-nox-longpriority

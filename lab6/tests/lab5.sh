#!/bin/sh
# Run the previous lab's process tests against a clean copy of this kernel.
# The two graders inject different tests and must use separate trees.
set -eu
cd "$(dirname "$0")/.."
previous=$(cd ../lab5 && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
tar --exclude=bin --exclude=obj -cf - . | tar -C "$tmp" -xf -
cd "$tmp"
cp "$previous/user/cowtest.c" user/
timeout 60 make -s -j4 run-nox-cowtest > cow.txt || { cat cow.txt; exit 1; }
grep -F 'cowtest pass.' cow.txt
grep -F 'init check memory pass.' cow.txt

# Clean out the non-grading build before the injector adds its test hooks.
make -s clean
python3 "$previous/tools/inject.py" "$tmp"
sh "$previous/tools/grade.sh"

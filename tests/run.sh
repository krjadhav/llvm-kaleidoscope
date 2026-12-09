#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
tests/smoke.sh
python3 tests/grad.py
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
build/kaleidoscope --emit-ll examples/stepping.k -o "$work/sample.ll"
build/kaleidoscope --emit-asm examples/stepping.k -o "$work/sample.s"
build/kaleidoscope --emit-obj examples/stepping.k -o "$work/sample.o"
cc src/runtime/Main.c "$work/sample.o" -o "$work/sample"
test "$("$work/sample")" = 10

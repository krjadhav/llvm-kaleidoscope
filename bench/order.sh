#!/usr/bin/env bash
# N1 experiment: mem2reg before vs after the AD transform.
set -eu
cd "$(dirname "$0")/.."
export PATH="$(brew --prefix llvm)/bin:$PATH"
cmake --build build >&2
build/kal-order bench/order.k build/order-a.ll build/order-b.ll
llc -O2 build/order-a.ll -o build/order-a.s
llc -O2 build/order-b.ll -o build/order-b.s
count() { grep -cE '^[[:space:]]+[a-z]' "$1"; }
echo "A arm64 instructions: $(count build/order-a.s)"
echo "B arm64 instructions: $(count build/order-b.s)"

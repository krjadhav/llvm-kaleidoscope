#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
export PATH="$(brew --prefix llvm)/bin:$PATH"
cmake --build build >&2
build/kaleidoscope --emit-ll bench/kernels.k -o build/bench.ll
plugin="$(brew --prefix enzyme)/lib/ClangEnzyme-23.dylib"
baseline=Enzyme
if ! clang++ -O2 -ffp-contract=off -dynamiclib -Xclang -load -Xclang "$plugin" bench/enzyme.cpp -o build/baseline.dylib; then
  baseline='hand-written C'
  clang -O2 -ffp-contract=off -dynamiclib bench/manual.c -o build/baseline.dylib
fi
echo '| Library | Function | ns/call | Notes |'
echo '|---|---|---:|---|'
build/kal-bench build/bench.ll build/baseline.dylib "$baseline"

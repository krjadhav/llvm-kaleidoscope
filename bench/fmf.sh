#!/usr/bin/env bash
# N2 experiment: fast-math ablation on the degree-10 polynomial.
#   none: no fast-math flags
#   safe: reassoc contract nnan ninf nsz arcp (no afn)
#   all:  safe + afn
set -eu
cd "$(dirname "$0")/.."
export PATH="$(brew --prefix llvm)/bin:$PATH"
cmake --build build >&2
for mode in none safe all; do
  build/kaleidoscope --fmf="$mode" --emit-ll bench/kernels.k -o "build/fmf-$mode.ll"
  llc -O2 "build/fmf-$mode.ll" -o "build/fmf-$mode.s"
  total=$(grep -cE '^[[:space:]]+[a-z]' "build/fmf-$mode.s")
  fmadd=$(grep -c fmadd "build/fmf-$mode.s" || true)
  echo "| $mode | $total | $fmadd |"
  build/kal-bench "build/fmf-$mode.ll" - -
done

#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../.."
export PATH="$(brew --prefix llvm)/bin:$PATH"
cmake --build build
for diagram in ast-example pipeline; do
  dot -Tsvg "assets/src/$diagram.dot" -o "assets/$diagram.svg"
done
build/kaleidoscope --emit-raw-ll < assets/src/fib.k > assets/ir-before-opt.ll
build/kaleidoscope --emit-ll < assets/src/fib.k > assets/ir-after-opt.ll
build/kaleidoscope --emit-ll < assets/src/cube.k > build/cube.ll
"${PYTHON:-python3}" assets/src/figures.py

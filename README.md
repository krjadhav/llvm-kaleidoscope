# Kaleidoscope with reverse-mode differentiation

This C++17 compiler extends LLVM's Kaleidoscope language with a `grad` keyword. Define `cube(x) = x*x*x`, and the compiler emits native code for both the value and the derivative, then runs them through LLVM's just-in-time compiler (JIT) at single-digit-nanosecond cost. Two benchmark experiments in this repo produced counterintuitive results: six fast-math flag bits beat every pass-pipeline tweak tried, and a popular pass-ordering hypothesis fell apart on a real kernel.

## Build and try it

The project needs CMake 3.20 or later, a C++17 compiler, and LLVM 23.1.7. On macOS with Homebrew LLVM, run this from the repository root. For other LLVM installations, point `LLVM_DIR` at the directory containing `LLVMConfig.cmake`.

```sh
export PATH="$(brew --prefix llvm)/bin:$PATH"
CC=clang CXX=clang++ cmake -S . -B build -DLLVM_DIR="$(llvm-config --cmakedir)"
cmake --build build
build/kaleidoscope
```

```text
kaleidoscope REPL (LLVM 23.1.7)
> def cube(x) x*x*x
> cube(2)
=> 8
> grad cube(2)
=> 12
```

The first result is the value of the cube. The second is its slope, `3*x*x` at the same input. For a function with several parameters, `grad f(...)` differentiates with respect to the first one; select another by name with `grad(y) f(3,4)`.

## Command-line surface

| Flag | Effect |
| --- | --- |
| `--ast <file>` | Print the parsed syntax tree |
| `--emit-raw-ll` | Print IR before optimization |
| `--emit-ll`, `--emit-asm`, `--emit-obj` | Print or write optimized IR, assembly, or an object file (uses `llc`) |
| `-O0` to `-O3` | Optimization level for emitted IR (default `-O2`) |
| `--fmf=none\|safe\|all` | Fast-math flags on floating-point ops (default `none`) |
| `--version` | Print the compiler version |

## How the compiler handles `grad`

![Compiler pipeline from lexer and parser through the syntax tree, differentiation, LLVM optimization, and JIT or object output](assets/pipeline.svg)

The transform runs on the syntax tree, not on LLVM IR. For straight-line arithmetic (`+`, `-`, `*`, unary minus, and calls to other nonrecursive functions), the compiler walks the primal tree forward, records one tape node per operation, then walks the tape backward and emits a pullback for each node. Every gradient accumulator is an `alloca` slot initialized to zero; calls are inlined at the tree level so `grad` sees through helper functions. LLVM's scalar-to-register promotion (`mem2reg`) then collapses the accumulator slots into clean SSA form, alongside the original function.

Here is the optimized IR the compiler emits for `cube(x) = x*x*x` next to its derivative:

```llvm
define double @cube(double %x) {
entry:
  %mul  = fmul double %x, %x
  %mul5 = fmul double %x, %mul
  ret double %mul5
}

define double @slope(double %x) {
entry:
  %0 = fmul double %x, %x
  %1 = fadd double %x, 0.0
  %2 = fmul double %x, %1
  %3 = fadd double %0, %2
  %4 = fadd double %2, %3
  ret double %4
}
```

The adjoint computes `3*x*x`; with the `nsz` flag set, `%1` folds to `%x` and the sums collapse further. The same pair appears side by side in [grad-ir-diff.svg](assets/grad-ir-diff.svg). The transform deliberately stops at straight-line arithmetic: branches, loops, and external calls inside the differentiated function fall outside the supported subset. The rest of the language (conditionals, loops, mutable variables, recursion, user-defined operators) works normally outside `grad`. See the [reverse pass](src/grad/Reverse.cpp).

## Inspect the compiler's output

Follow recursive Fibonacci through the compiler using the same source at each stage.

```sh
build/kaleidoscope --ast assets/src/fib.k
build/kaleidoscope --emit-raw-ll < assets/src/fib.k
build/kaleidoscope --emit-ll < assets/src/fib.k
```

Compare the [syntax tree](assets/ast-example.svg), [raw LLVM IR](assets/ir-before-opt.ll), and [optimized LLVM IR](assets/ir-after-opt.ll). The optimizer deletes every alloca and leaves a two-block function with a phi node at the merge point.

To build a standalone program, emit an object and link it with the C entry point. This example prints `10`.

```sh
build/kaleidoscope -O0 --emit-obj examples/stepping.k -o build/stepping.o
cc src/runtime/Main.c build/stepping.o -o build/stepping
build/stepping
```

File input carries source locations into the object file, so you can [step through Kaleidoscope code in LLDB](examples/debugging.md).

## Findings from the benchmarks

All numbers come from an Apple M3 Max running LLVM and Clang 23.1.7 and Enzyme 0.0.312, compiled for native arm64. The kernel is a degree-ten polynomial in Horner form; timings are the median of seven batches of a million calls.

![Benchmark bar chart](assets/bench-chart.svg)

### Six fast-math flag bits beat every pass tweak

Emitting `reassoc | contract | nnan | ninf | nsz | arcp` on every floating-point operation (the `--fmf=safe` mode) more than doubled throughput. Reproduce with `bash bench/fmf.sh`.

| FMF mode | arm64 instructions | `fmadd` count | poly ns/call | grad poly ns/call |
| --- | ---: | ---: | ---: | ---: |
| `none` | 144 | 0 | 2.19 | 4.83 |
| `safe` | 100 | 40 | 0.98 | 2.09 |
| `all` (adds `afn`) | 100 | 40 | 0.98 | 2.09 |

`contract` does the work: it fuses 40 multiply-add pairs into arm64 `fmadd` instructions across the primal and the adjoint. `afn` changes nothing on polynomials because there are no transcendentals to approximate, which means the usual fast-math-versus-gradients worry only bites code that actually calls `sin`, `cos`, or `exp`. An Enzyme build of the same kernel with matching contraction runs at 2.25 ns versus our 2.09 ns, so the honest claim is parity, not a win; an earlier "we beat Enzyme" measurement turned out to be a fast-math mismatch, not an autodiff-quality difference.

### Pass ordering does not matter at this scale

A reasonable hypothesis says: promote allocas to registers before differentiating, or after, and the results will differ. They do not. Building the same module both ways, either by this compiler (`bench/order.sh`) or by Enzyme at IR level, both orderings converge to the identical 72-instruction module, and `llc -O2` produces the same 75 arm64 instructions either way. Enzyme produces 28 arm64 instructions in both orderings as well. Ordering only pays when the optimizer can unlock structure the transform would otherwise freeze, and a ten-term Horner loop has none.

## Check correctness and measure performance

Run `bash tests/run.sh` after building. The suite uses Python 3 to check derivatives against analytic values and central differences. It also exercises the JIT and links and runs an emitted object.

The benchmark scripts target macOS with Homebrew LLVM. Run them individually to reproduce each experiment.

| Command | What it measures |
| --- | --- |
| `bash bench/run.sh` | JIT kernels, central differences, and an Enzyme comparison with a hand-written C fallback |
| `bash bench/order.sh` | Instruction counts with register promotion before and after differentiation |
| `bash bench/fmf.sh` | Timings and instruction counts under three fast-math settings |

To regenerate the diagrams, IR snapshots, and charts, run `bash assets/src/generate.sh` with Graphviz and Python's Matplotlib installed. The timing chart reads the recorded benchmark table.

# Scalar kernels on Apple Silicon

Run `bench/run.sh` from the checkout. LLVM and Clang 23.1.7, Enzyme
0.0.312, native arm64, O2. Each row is the median of seven batches after
a warm call and a value check. Timings include the indirect call, input
generation and checksum accumulation. JIT compilation, lookup and parsing
are outside the timer. Scalar inputs cycle through 256 values near 1.
The polynomial is the degree-ten sum of powers evaluated in Horner form.
Central differences use h = 0.00001. Enzyme differentiates the same recurrence
in C++ with contraction disabled.
Apple M3 Max

| Library | Function | ns/call | Notes |
|---|---|---:|---|
| Kaleidoscope JIT | poly | 2.280 | 1000000 calls/sample |
| Kaleidoscope JIT | fib(30) | 2793295.800 | 10 calls/sample |
| Kaleidoscope JIT | grad poly | 4.947 | 1000000 calls/sample |
| central difference JIT | grad poly | 4.077 | 1000000 calls/sample |
| Enzyme | grad poly | 3.682 | 1000000 calls/sample |

## N1: mem2reg before vs after the AD transform (2026-12-09)

Reproduce: `bash bench/order.sh` (ours) and the `opt -load-pass-plugin`
lines below (Enzyme). Fixture: `bench/order.k` (degree-10 poly + `grad`).

`Module::getInstructionCount()` per stage, `kal-order bench/order.k`:

| Variant | Stage | IR instructions |
|---|---|---:|
| A (AD, then mem2reg) | primal alloca-form | 32 |
| A | post-AD (pre-mem2reg) | 268 |
| A | post-mem2reg | 96 |
| A | post-O2 | 72 |
| B (mem2reg, then AD) | primal alloca-form | 32 |
| B | primal post-mem2reg | 20 |
| B | post-AD | 256 |
| B | post-O2 | 72 |

`llc -O2` arm64 instruction count: A = 75, B = 75.

Enzyme on the same kernel (`bench/enzyme.cpp`, O0 bitcode, LLVMEnzyme-23
pass plugin): AD-first = `opt -passes=enzyme` then `opt -O2`; AD-after-opt =
`opt -O2` then `-passes=enzyme` then cleanup `opt -O2`.

| Variant | arm64 instrs | fmadd | ns/call (grad poly) |
|---|---:|---:|---:|
| Enzyme AD-first | 28 | 17 | 4.098 |
| Enzyme AD-after-opt | 28 | 16 | 4.231 |

Interpretation: the hypothesis from HINTS.md is falsified at tutorial scale.
AST-level AD never reads primal IR (it re-traces the AST), so pass ordering
cannot perturb it, and both orderings converge to the same 72-instruction
module. Even IR-level AD (Enzyme) shows no ordering effect on a kernel this
small; the paper's 4.2x geomean comes from workloads where the optimizer
unlocks cross-function structure the AD would otherwise freeze — a 10-term
Horner loop has none.

## N2: fast-math ablation on the degree-10 polynomial (2026-12-09)

Reproduce: `bash bench/fmf.sh`. Modes: none = no FMF; safe =
reassoc|contract|nnan|ninf|nsz|arcp; all = safe + afn. Whole-module arm64
counts after `llc -O2` on `bench/kernels.k`; timings via `kal-bench`.

| FMF | arm64 instrs | fmadd | poly ns/call | grad poly ns/call |
|---|---:|---:|---:|---:|
| none | 144 | 0 | 2.186 | 4.833 |
| safe | 100 | 40 | 0.980 | 2.086 |
| all  | 100 | 40 | 0.981 | 2.091 |

Enzyme controls (same machine, same LLVM 23.1.7):

| Baseline | grad poly ns/call |
|---|---:|
| Enzyme, -ffp-contract=off | 3.006 |
| Enzyme, default contract (16 fmadd) | 2.247 |
| Kaleidoscope safe FMF | 2.086 |

Interpretation: `contract` alone is worth 2.2x on the primal and 2.3x on the
adjoint — the single largest lever measured in this project, from six flag
bits set on the IRBuilder. `afn` changes nothing on polynomial kernels (no
transcendentals to approximate), so the AD-safety worry only bites sin/cos/
exp code. The v0.8.0 "we beat Enzyme" row was really a fast-math mismatch:
with matched contraction Enzyme runs 2.25 ns vs our 2.09 ns — parity within
noise, not a 1.6x win.

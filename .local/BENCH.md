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

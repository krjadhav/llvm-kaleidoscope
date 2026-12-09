// Runtime builtins available to Kaleidoscope programs via `extern`. In JIT
// mode they are exported from the REPL binary itself; in AOT mode the same
// functions ship in the runtime stub that executables link against.

#include <cstdio>
#include <ctime>

extern "C" {

// Writes one character, returns 0.0.
double putchard(double X) {
  std::putchar(static_cast<int>(X));
  return 0.0;
}

// Prints a number on its own line, returns it.
double printd(double X) {
  std::printf("%.10g\n", X);
  return X;
}

// Wall-clock seconds, for benchmarking.
double now() {
  timespec TS;
  clock_gettime(CLOCK_MONOTONIC, &TS);
  return static_cast<double>(TS.tv_sec) + static_cast<double>(TS.tv_nsec) * 1e-9;
}

} // extern "C"

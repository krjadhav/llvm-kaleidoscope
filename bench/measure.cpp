#include "jit/JIT.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <dlfcn.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Support/SourceMgr.h>

using Kernel = double (*)(double);
static void measure(const char *Library, const char *Name, Kernel Fn, bool Fib,
                    double Expected) {
  if (std::abs(Fn(Fib ? 30 : 1) - Expected) > 1e-5)
    throw std::runtime_error(std::string("incorrect result: ") + Name);
  int Count = Fib ? 10 : 1000000;
  std::array<double, 7> Samples;
  volatile double Sink = 0;
  for (auto &Sample : Samples) {
    double Sum = 0;
    auto Start = std::chrono::steady_clock::now();
    for (int I = 0; I < Count; ++I)
      Sum += Fn(Fib ? 30 : 1.0 + (I & 255) * 1e-6);
    Sample = std::chrono::duration<double, std::nano>(
                 std::chrono::steady_clock::now() - Start)
                 .count() /
             Count;
    Sink = Sum;
  }
  (void)Sink;
  std::sort(Samples.begin(), Samples.end());
  std::printf("| %s | %s | %.3f | %d calls/sample |\n", Library, Name,
              Samples[3], Count);
}

int main(int argc, char **argv) {
  if (argc != 4)
    return 2;
  llvm::ExitOnError Check;
  auto J = Check(kal::KaleidoscopeJIT::create());
  auto Context = std::make_unique<llvm::LLVMContext>();
  llvm::SMDiagnostic Error;
  auto Module = llvm::parseIRFile(argv[1], Error, *Context);
  if (!Module) {
    Error.print(argv[0], llvm::errs());
    return 1;
  }
  Check(J->addModule({std::move(Module), std::move(Context)}));
  auto get = [&](const char *Name) {
    return Check(J->lookup(Name)).toPtr<Kernel>();
  };
  measure("Kaleidoscope JIT", "poly", get("poly"), false, 11);
  if (std::string(argv[2]) == "-")
    return 0;
  measure("Kaleidoscope JIT", "fib(30)", get("fib"), true, 832040);
  measure("Kaleidoscope JIT", "grad poly", get("derivative"), false, 55);
  measure("central difference JIT", "grad poly", get("fd"), false, 55);
  auto *Library = dlopen(argv[2], RTLD_NOW);
  if (!Library) {
    std::fprintf(stderr, "%s\n", dlerror());
    return 1;
  }
  auto Fn = reinterpret_cast<Kernel>(dlsym(Library, "baseline"));
  if (!Fn)
    return 1;
  measure(argv[3], "grad poly", Fn, false, 55);
  dlclose(Library);
}

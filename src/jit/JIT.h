#pragma once

#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/ExecutionEngine/Orc/ThreadSafeModule.h>

#include <memory>

namespace kal {

// Thin wrapper over an OrcV2 LLJIT instance. One instance serves a whole
// REPL session; every Kaleidoscope definition lands in its own module so
// earlier definitions stay valid as the session grows.
class KaleidoscopeJIT {
public:
  static llvm::Expected<std::unique_ptr<KaleidoscopeJIT>> create();
  ~KaleidoscopeJIT();

  KaleidoscopeJIT(const KaleidoscopeJIT &) = delete;
  KaleidoscopeJIT &operator=(const KaleidoscopeJIT &) = delete;

  // Adds a module and returns its resource tracker, so one-shot modules
  // (top-level expression wrappers) can be released after execution.
  llvm::Expected<llvm::orc::ResourceTrackerSP>
  addModule(llvm::orc::ThreadSafeModule M);

  llvm::Expected<llvm::orc::ExecutorAddr> lookup(llvm::StringRef Name);

  explicit KaleidoscopeJIT(std::unique_ptr<llvm::orc::LLJIT> J);

private:
  std::unique_ptr<llvm::orc::LLJIT> J;
};

} // namespace kal

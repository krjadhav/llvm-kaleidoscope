#include "JIT.h"

#include <llvm/ExecutionEngine/Orc/EPCDynamicLibrarySearchGenerator.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/TargetSelect.h>

extern "C" double putchard(double);
extern "C" double printd(double);
extern "C" double now();

namespace kal {

KaleidoscopeJIT::KaleidoscopeJIT(std::unique_ptr<llvm::orc::LLJIT> J)
    : J(std::move(J)) {}

KaleidoscopeJIT::~KaleidoscopeJIT() = default;

llvm::Expected<std::unique_ptr<KaleidoscopeJIT>> KaleidoscopeJIT::create() {
  llvm::InitializeNativeTarget();
  llvm::InitializeNativeTargetAsmPrinter();

  auto J = llvm::orc::LLJITBuilder().create();
  if (!J)
    return J.takeError();

  auto &JD = (*J)->getMainJITDylib();
  llvm::orc::SymbolMap Symbols;
  auto Flags = llvm::JITSymbolFlags::Exported | llvm::JITSymbolFlags::Absolute;
  auto bind = [&](llvm::StringRef Name, auto *Fn) {
    Symbols[(*J)->mangleAndIntern(Name)] = {
        llvm::orc::ExecutorAddr::fromPtr(Fn), Flags};
  };
  bind("putchard", putchard);
  bind("printd", printd);
  bind("now", now);
  if (auto Err = JD.define(llvm::orc::absoluteSymbols(std::move(Symbols))))
    return Err;
  auto Generator =
      llvm::orc::EPCDynamicLibrarySearchGenerator::GetForTargetProcess(
          (*J)->getExecutionSession(), (*J)->getDylibMgr());
  if (!Generator)
    return Generator.takeError();
  (*J)->getMainJITDylib().addGenerator(std::move(*Generator));

  return std::make_unique<KaleidoscopeJIT>(std::move(*J));
}

llvm::Expected<llvm::orc::ResourceTrackerSP>
KaleidoscopeJIT::addModule(llvm::orc::ThreadSafeModule M) {
  auto &JD = J->getMainJITDylib();
  auto RT = JD.createResourceTracker();
  if (auto Err = J->addIRModule(RT, std::move(M)))
    return Err;
  return RT;
}

llvm::Expected<llvm::orc::ExecutorAddr>
KaleidoscopeJIT::lookup(llvm::StringRef Name) {
  return J->lookup(Name);
}

} // namespace kal

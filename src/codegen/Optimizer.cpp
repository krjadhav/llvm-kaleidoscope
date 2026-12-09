#include "Optimizer.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/PassManager.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Transforms/Utils/Mem2Reg.h>

namespace kal {

void promoteMemoryToRegister(llvm::Module &M) {
  llvm::PassBuilder PB;
  llvm::FunctionAnalysisManager FAM;
  PB.registerFunctionAnalyses(FAM);

  llvm::FunctionPassManager FPM;
  FPM.addPass(llvm::PromotePass());
  for (llvm::Function &F : M) {
    if (!F.isDeclaration())
      FPM.run(F, FAM);
  }
}

void optimizeModule(llvm::Module &M, unsigned OptLevel) {
  if (OptLevel == 0) {
    promoteMemoryToRegister(M);
    return;
  }

  llvm::PassBuilder PB;
  llvm::LoopAnalysisManager LAM;
  llvm::FunctionAnalysisManager FAM;
  llvm::CGSCCAnalysisManager CGAM;
  llvm::ModuleAnalysisManager MAM;
  PB.registerModuleAnalyses(MAM);
  PB.registerCGSCCAnalyses(CGAM);
  PB.registerFunctionAnalyses(FAM);
  PB.registerLoopAnalyses(LAM);
  PB.crossRegisterProxies(LAM, FAM, CGAM, MAM);

  llvm::OptimizationLevel Level = llvm::OptimizationLevel::O2;
  if (OptLevel == 1)
    Level = llvm::OptimizationLevel::O1;
  else if (OptLevel >= 3)
    Level = llvm::OptimizationLevel::O3;

  promoteMemoryToRegister(M);
  llvm::ModulePassManager MPM = PB.buildPerModuleDefaultPipeline(Level);
  MPM.run(M, MAM);
}

} // namespace kal

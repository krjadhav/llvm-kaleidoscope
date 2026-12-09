// mem2reg-ordering experiment (N1).
//
// Builds the same grad fixture twice and prints Module::getInstructionCount()
// at each pipeline stage:
//   A: emit primal + adjoint (alloca form) -> mem2reg -> O2
//   B: emit primal -> mem2reg -> emit adjoint -> O2 (internal mem2reg only)
// Writes both post-O2 modules so a driver script can diff llc -O2 output.
//
// Usage: kal-order <fixture.k> <a.ll> <b.ll>
#include "../src/codegen/CodeGen.h"
#include "../src/codegen/Optimizer.h"
#include "../src/driver/Program.h"
#include "../src/parser/Parser.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Support/raw_ostream.h>

#include <fstream>
#include <sstream>
#include <string>

namespace {

kal::Program parseProgram(const std::string &Source) {
  kal::PrecedenceTable Precedence = kal::defaultPrecedenceTable();
  kal::Parser P(Source, Precedence);
  kal::Program Prog;
  while (!P.atEnd()) {
    P.skipSemicolons();
    if (P.atEnd())
      break;
    switch (P.peekKind()) {
    case kal::TokenKind::Def:
      Prog.addFunction(P.parseFunctionDef());
      break;
    case kal::TokenKind::Extern:
      Prog.addExtern(P.parseExternDecl());
      break;
    default:
      Prog.addTopExpr(P.parseExpression());
      break;
    }
  }
  return Prog;
}

// The O2 default pipeline without the explicit promoteMemoryToRegister that
// kal::optimizeModule prepends; ordering B relies on the pipeline's own
// promotion point.
void runO2(llvm::Module &M) {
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
  auto MPM = PB.buildPerModuleDefaultPipeline(llvm::OptimizationLevel::O2);
  MPM.run(M, MAM);
}

void report(const char *Variant, const char *Stage, const llvm::Module &M) {
  llvm::outs() << Variant << " | " << Stage << " | " << M.getInstructionCount()
               << "\n";
}

void writeModule(llvm::Module &M, const std::string &Path) {
  std::error_code EC;
  llvm::raw_fd_ostream OS(Path, EC);
  if (EC)
    throw std::runtime_error("cannot write " + Path + ": " + EC.message());
  M.print(OS, nullptr);
}

void emitPrototypes(kal::CodeGen &CG, kal::Program &Prog) {
  for (const auto &KV : Prog.ProtosOwned)
    CG.emitExtern(*KV.second);
}

} // namespace

int main(int argc, char **argv) {
  if (argc != 4) {
    llvm::errs() << "usage: kal-order <fixture.k> <a.ll> <b.ll>\n";
    return 2;
  }
  std::ifstream In(argv[1]);
  if (!In) {
    llvm::errs() << "cannot open " << argv[1] << "\n";
    return 1;
  }
  std::ostringstream SS;
  SS << In.rdbuf();
  const std::string Source = SS.str();

  {
    // A: AD first. Codegen inlines the adjoint (alloca accumulators) into the
    // derivative definition; one mem2reg promotes primal and adjoint slots
    // together, then the O2 pipeline runs.
    kal::Program Prog = parseProgram(Source);
    llvm::LLVMContext Ctx;
    kal::CodeGenOptions Options;
    Options.AOT = true;
    kal::CodeGen CG(Ctx, Prog.tables(), Options);
    emitPrototypes(CG, Prog);
    for (const auto &KV : Prog.DefsOwned) {
      if (KV.first != "derivative")
        CG.emitFunction(*KV.second);
    }
    report("A", "primal alloca-form", CG.getModule());
    for (const auto &KV : Prog.DefsOwned) {
      if (KV.first == "derivative")
        CG.emitFunction(*KV.second);
    }
    report("A", "post-AD (pre-mem2reg)", CG.getModule());
    kal::promoteMemoryToRegister(CG.getModule());
    report("A", "post-mem2reg", CG.getModule());
    runO2(CG.getModule());
    report("A", "post-O2", CG.getModule());
    writeModule(CG.getModule(), argv[2]);
  }
  {
    // B: mem2reg first. The primal definitions are promoted to SSA before the
    // adjoint is emitted; the O2 pipeline's internal promotion point handles
    // the adjoint accumulator slots.
    kal::Program Prog = parseProgram(Source);
    llvm::LLVMContext Ctx;
    kal::CodeGenOptions Options;
    Options.AOT = true;
    kal::CodeGen CG(Ctx, Prog.tables(), Options);
    emitPrototypes(CG, Prog);
    for (const auto &KV : Prog.DefsOwned) {
      if (KV.first != "derivative")
        CG.emitFunction(*KV.second);
    }
    report("B", "primal alloca-form", CG.getModule());
    kal::promoteMemoryToRegister(CG.getModule());
    report("B", "primal post-mem2reg", CG.getModule());
    for (const auto &KV : Prog.DefsOwned) {
      if (KV.first == "derivative")
        CG.emitFunction(*KV.second);
    }
    report("B", "post-AD", CG.getModule());
    runO2(CG.getModule());
    report("B", "post-O2", CG.getModule());
    writeModule(CG.getModule(), argv[3]);
  }
  return 0;
}

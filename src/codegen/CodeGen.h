#pragma once

#include "../ast/Expr.h"
#include "../ast/Function.h"
#include "../ast/Prototype.h"

#include <llvm/IR/IRBuilder.h>

#include <map>
#include <memory>
#include <string>

namespace llvm {
class DIBuilder;
class DIFile;
class AllocaInst;
class LLVMContext;
class Module;
class Value;
class Function;
} // namespace llvm

namespace kal {

class BinaryExpr;
class CallExpr;
class ForExpr;
class GradExpr;
class IfExpr;
class NumberExpr;
class UnaryExpr;
class VarExpr;
class VariableExpr;

// Non-owning views of the driver's symbol tables. Prototypes cover extern
// declarations and defined functions; Defs additionally exposes function
// bodies so `grad` can synthesize adjoints from the primal AST.
struct SymbolTables {
  const std::map<std::string, const Prototype *> *Protos = nullptr;
  const std::map<std::string, Function *> *Defs = nullptr;
};

struct CodeGenOptions {
  bool AOT = false;    // Mangle a user `main` to `kal_main` for linking.
  unsigned AnonId = 0; // Counter for top-level expression wrappers.
  // Fast-math flags applied to every floating-point op the builder creates,
  // in both primal and adjoint code. Default is none.
  llvm::FastMathFlags FMF;
};

// Lowers ASTs into one LLVM module. All mutable locals (parameters and
// `var` bindings) live in entry-block allocas; the mem2reg pass promotes
// them to SSA afterwards.
class CodeGen {
public:
  CodeGen(llvm::LLVMContext &Ctx, const SymbolTables &Syms,
          CodeGenOptions Opts);
  ~CodeGen();

  CodeGen(const CodeGen &) = delete;
  CodeGen &operator=(const CodeGen &) = delete;

  llvm::Module &getModule() { return *M; }
  std::unique_ptr<llvm::Module> takeModule() { return std::move(M); }
  llvm::LLVMContext &getContext() { return Ctx; }
  llvm::IRBuilder<> &getBuilder() { return Builder; }

  void enableDebug(const std::string &Path, bool Optimized);
  void finishDebug();

  // Top-level emitters. Each returns the function it created.
  llvm::Function *emitExtern(const Prototype &P);
  llvm::Function *emitFunction(Function &F);
  llvm::Function *emitTopLevelExpr(Expr &E);

  // Wrapper-function protocol used by the AOT driver to build an entry
  // point that runs every top-level expression in order.
  llvm::Function *beginWrapper(const std::string &Name);
  void endWrapper(llvm::Value *ReturnValue);

  llvm::Value *emitExpr(Expr &E);
  llvm::Function *getOrCreateDecl(const Prototype &P);

  std::string mangleName(const std::string &Name) const;

private:
  llvm::Value *emitNumber(NumberExpr &E);
  llvm::Value *emitVariable(VariableExpr &E);
  llvm::Value *emitUnary(UnaryExpr &E);
  llvm::Value *emitBinary(BinaryExpr &E);
  llvm::Value *emitCall(CallExpr &E);
  llvm::Value *emitIf(IfExpr &E);
  llvm::Value *emitFor(ForExpr &E);
  llvm::Value *emitVar(VarExpr &E);
  llvm::Value *emitGrad(GradExpr &E);

  llvm::AllocaInst *createEntryAlloca(llvm::Function *F,
                                      const std::string &Name);
  const Prototype *findProto(const std::string &Name) const;

  llvm::LLVMContext &Ctx;
  SymbolTables Syms;
  CodeGenOptions Opts;
  std::unique_ptr<llvm::Module> M;
  llvm::IRBuilder<> Builder;
  std::unique_ptr<llvm::DIBuilder> Debug;
  llvm::DIFile *SourceFile = nullptr;
  std::map<std::string, llvm::AllocaInst *> NamedValues;
};

} // namespace kal

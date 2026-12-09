#include "CodeGen.h"

#include "../ast/BinaryExpr.h"
#include "../ast/CallExpr.h"
#include "../ast/ForExpr.h"
#include "../ast/GradExpr.h"
#include "../ast/IfExpr.h"
#include "../ast/NumberExpr.h"
#include "../ast/UnaryExpr.h"
#include "../ast/VarExpr.h"
#include "../ast/VariableExpr.h"
#include "CodegenError.h"

#include <filesystem>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DIBuilder.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>

namespace kal {

CodeGen::CodeGen(llvm::LLVMContext &Ctx, const SymbolTables &Syms,
                 CodeGenOptions Opts)
    : Ctx(Ctx), Syms(Syms), Opts(Opts),
      M(std::make_unique<llvm::Module>("kaleidoscope", Ctx)),
      Builder(this->Ctx) {}

CodeGen::~CodeGen() = default;

void CodeGen::enableDebug(const std::string &Path, bool Optimized) {
  auto Source = std::filesystem::absolute(Path);
  Debug = std::make_unique<llvm::DIBuilder>(*M);
  SourceFile = Debug->createFile(Source.filename().string(),
                                 Source.parent_path().string());
  Debug->createCompileUnit(llvm::dwarf::DW_LANG_C, SourceFile, "kaleidoscope",
                           Optimized, "", 0, "",
                           llvm::DICompileUnit::LineTablesOnly);
  M->addModuleFlag(llvm::Module::Warning, "Debug Info Version",
                   llvm::DEBUG_METADATA_VERSION);
  M->addModuleFlag(llvm::Module::Warning, "Dwarf Version", 4);
}
void CodeGen::finishDebug() {
  if (Debug)
    Debug->finalize();
}

std::string CodeGen::mangleName(const std::string &Name) const {
  if (Opts.AOT && Name == "main")
    return "kal_main";
  return Name;
}

const Prototype *CodeGen::findProto(const std::string &Name) const {
  if (!Syms.Protos)
    return nullptr;
  auto It = Syms.Protos->find(Name);
  return It == Syms.Protos->end() ? nullptr : It->second;
}

llvm::Function *CodeGen::getOrCreateDecl(const Prototype &P) {
  const std::string Name = mangleName(P.getName());
  if (auto *F = M->getFunction(Name))
    return F;

  std::vector<llvm::Type *> Doubles(P.getNumArgs(),
                                    llvm::Type::getDoubleTy(Ctx));
  auto *FT = llvm::FunctionType::get(llvm::Type::getDoubleTy(Ctx), Doubles,
                                     /*isVarArg=*/false);
  return llvm::Function::Create(FT, llvm::Function::ExternalLinkage, Name, *M);
}

llvm::Function *CodeGen::emitExtern(const Prototype &P) {
  return getOrCreateDecl(P);
}

llvm::AllocaInst *CodeGen::createEntryAlloca(llvm::Function *F,
                                             const std::string &Name) {
  llvm::IRBuilder<> Tmp(&F->getEntryBlock(), F->getEntryBlock().begin());
  return Tmp.CreateAlloca(llvm::Type::getDoubleTy(Ctx), nullptr, Name);
}

llvm::Function *CodeGen::emitFunction(Function &F) {
  const Prototype &P = F.getPrototype();
  llvm::Function *Fn = getOrCreateDecl(P);
  if (!Fn->empty())
    throw CodegenError("redefinition of function '" + P.getName() + "'",
                       P.getLine(), P.getCol());

  llvm::BasicBlock *BB = llvm::BasicBlock::Create(Ctx, "entry", Fn);
  Builder.SetInsertPoint(BB);

  Builder.SetCurrentDebugLocation({});
  if (Debug) {
    auto *Type = Debug->createSubroutineType(Debug->getOrCreateTypeArray({}));
    auto *SP = Debug->createFunction(SourceFile, P.getName(), Fn->getName(),
                                     SourceFile, P.getLine(), Type, P.getLine(),
                                     llvm::DINode::FlagZero,
                                     llvm::DISubprogram::SPFlagDefinition);
    Fn->setSubprogram(SP);
    Builder.SetCurrentDebugLocation(
        llvm::DILocation::get(Ctx, P.getLine(), P.getCol(), SP));
  }
  NamedValues.clear();
  size_t Idx = 0;
  for (auto &Arg : Fn->args()) {
    const std::string &ArgName = P.getArgs()[Idx++];
    Arg.setName(ArgName);
    llvm::AllocaInst *Slot = createEntryAlloca(Fn, ArgName);
    Builder.CreateStore(&Arg, Slot);
    NamedValues[ArgName] = Slot;
  }

  llvm::Value *Body = emitExpr(F.getBody());
  Builder.CreateRet(Body);

  if (Debug)
    Debug->finalizeSubprogram(Fn->getSubprogram());
  if (llvm::verifyFunction(*Fn, &llvm::errs()))
    throw CodegenError("malformed IR in function '" + P.getName() + "'",
                       P.getLine(), P.getCol());
  return Fn;
}

llvm::Function *CodeGen::beginWrapper(const std::string &Name) {
  llvm::FunctionType *FT =
      llvm::FunctionType::get(llvm::Type::getDoubleTy(Ctx), false);
  llvm::Function *Fn =
      llvm::Function::Create(FT, llvm::Function::InternalLinkage, Name, *M);
  llvm::BasicBlock *BB = llvm::BasicBlock::Create(Ctx, "entry", Fn);
  Builder.SetInsertPoint(BB);
  Builder.SetCurrentDebugLocation({});
  NamedValues.clear();
  return Fn;
}

void CodeGen::endWrapper(llvm::Value *ReturnValue) {
  Builder.CreateRet(ReturnValue);
  llvm::Function *Fn = Builder.GetInsertBlock()->getParent();
  if (llvm::verifyFunction(*Fn, &llvm::errs()))
    throw CodegenError("malformed IR in wrapper function", 0, 0);
}

llvm::Function *CodeGen::emitTopLevelExpr(Expr &E) {
  llvm::Function *Fn =
      beginWrapper("__anon_expr_" + std::to_string(Opts.AnonId++));
  llvm::Value *V = emitExpr(E);
  endWrapper(V);
  return Fn;
}

llvm::Value *CodeGen::emitExpr(Expr &E) {
  if (auto *Scope = Builder.GetInsertBlock()->getParent()->getSubprogram())
    Builder.SetCurrentDebugLocation(
        llvm::DILocation::get(Ctx, E.getLine(), E.getCol(), Scope));
  switch (E.getKind()) {
  case Expr::Kind::Number:
    return emitNumber(static_cast<NumberExpr &>(E));
  case Expr::Kind::Variable:
    return emitVariable(static_cast<VariableExpr &>(E));
  case Expr::Kind::Unary:
    return emitUnary(static_cast<UnaryExpr &>(E));
  case Expr::Kind::Binary:
    return emitBinary(static_cast<BinaryExpr &>(E));
  case Expr::Kind::Call:
    return emitCall(static_cast<CallExpr &>(E));
  case Expr::Kind::If:
    return emitIf(static_cast<IfExpr &>(E));
  case Expr::Kind::For:
    return emitFor(static_cast<ForExpr &>(E));
  case Expr::Kind::Var:
    return emitVar(static_cast<VarExpr &>(E));
  case Expr::Kind::Grad:
    return emitGrad(static_cast<GradExpr &>(E));
  }
  throw CodegenError("unknown expression kind", E.getLine(), E.getCol());
}

llvm::Value *CodeGen::emitNumber(NumberExpr &E) {
  return llvm::ConstantFP::get(Ctx, llvm::APFloat(E.getValue()));
}

llvm::Value *CodeGen::emitVariable(VariableExpr &E) {
  auto It = NamedValues.find(E.getName());
  if (It == NamedValues.end())
    throw CodegenError("unknown variable '" + E.getName() + "'", E.getLine(),
                       E.getCol());
  return Builder.CreateLoad(llvm::Type::getDoubleTy(Ctx), It->second,
                            E.getName());
}

llvm::Value *CodeGen::emitUnary(UnaryExpr &E) {
  // A user-defined operator shadows the builtin.
  if (const Prototype *P = findProto("unary" + E.getOp())) {
    llvm::Function *Fn = getOrCreateDecl(*P);
    llvm::Value *Operand = emitExpr(E.getOperand());
    return Builder.CreateCall(Fn, {Operand}, "unary_" + E.getOp());
  }

  llvm::Value *Operand = emitExpr(E.getOperand());
  if (E.getOp() == "-")
    return Builder.CreateFNeg(Operand, "neg");
  if (E.getOp() == "!") {
    llvm::Value *IsZero = Builder.CreateFCmpOEQ(
        Operand, llvm::ConstantFP::get(Ctx, llvm::APFloat(0.0)), "not");
    return Builder.CreateUIToFP(IsZero, llvm::Type::getDoubleTy(Ctx));
  }
  throw CodegenError("unknown unary operator '" + E.getOp() + "'", E.getLine(),
                     E.getCol());
}

llvm::Value *CodeGen::emitBinary(BinaryExpr &E) {
  if (E.getOp() == "=") {
    if (E.getLHS().getKind() != Expr::Kind::Variable)
      throw CodegenError("left side of '=' must be a variable", E.getLine(),
                         E.getCol());
    auto *Var = static_cast<VariableExpr *>(&E.getLHS());
    auto It = NamedValues.find(Var->getName());
    if (It == NamedValues.end())
      throw CodegenError("unknown variable '" + Var->getName() + "'",
                         E.getLine(), E.getCol());
    llvm::Value *Val = emitExpr(E.getRHS());
    Builder.CreateStore(Val, It->second);
    return Val;
  }

  llvm::Value *L = emitExpr(E.getLHS());
  llvm::Value *R = emitExpr(E.getRHS());

  const std::string &Op = E.getOp();
  if (Op == "+")
    return Builder.CreateFAdd(L, R, "add");
  if (Op == "-")
    return Builder.CreateFSub(L, R, "sub");
  if (Op == "*")
    return Builder.CreateFMul(L, R, "mul");
  if (Op == "/")
    return Builder.CreateFDiv(L, R, "div");
  if (Op == "%")
    return Builder.CreateFRem(L, R, "rem");
  if (Op == "<" || Op == ">") {
    llvm::Value *Cmp = Op == "<" ? Builder.CreateFCmpOLT(L, R, "cmp")
                                 : Builder.CreateFCmpOGT(L, R, "cmp");
    return Builder.CreateUIToFP(Cmp, llvm::Type::getDoubleTy(Ctx), "bool");
  }

  if (const Prototype *P = findProto("binary" + Op)) {
    llvm::Function *Fn = getOrCreateDecl(*P);
    return Builder.CreateCall(Fn, {L, R}, "binop_" + Op);
  }
  throw CodegenError("unknown binary operator '" + Op + "'", E.getLine(),
                     E.getCol());
}

llvm::Value *CodeGen::emitCall(CallExpr &E) {
  const Prototype *P = findProto(E.getCallee());
  if (!P)
    throw CodegenError("unknown function '" + E.getCallee() + "'", E.getLine(),
                       E.getCol());
  if (P->getNumArgs() != E.getArgs().size())
    throw CodegenError("wrong number of arguments to '" + E.getCallee() +
                           "' (expected " + std::to_string(P->getNumArgs()) +
                           ", got " + std::to_string(E.getArgs().size()) + ")",
                       E.getLine(), E.getCol());

  llvm::Function *Fn = getOrCreateDecl(*P);
  std::vector<llvm::Value *> Args;
  for (auto &A : E.getArgs())
    Args.push_back(emitExpr(*A));
  return Builder.CreateCall(Fn, Args, E.getCallee());
}

llvm::Value *CodeGen::emitIf(IfExpr &E) {
  llvm::Value *Cond = emitExpr(E.getCond());
  Cond = Builder.CreateFCmpONE(
      Cond, llvm::ConstantFP::get(Ctx, llvm::APFloat(0.0)), "ifcond");

  llvm::Function *Fn = Builder.GetInsertBlock()->getParent();
  llvm::BasicBlock *ThenBB = llvm::BasicBlock::Create(Ctx, "then", Fn);
  llvm::BasicBlock *ElseBB = llvm::BasicBlock::Create(Ctx, "else");
  llvm::BasicBlock *MergeBB = llvm::BasicBlock::Create(Ctx, "ifcont");

  Builder.CreateCondBr(Cond, ThenBB, ElseBB);

  Builder.SetInsertPoint(ThenBB);
  llvm::Value *ThenV = emitExpr(E.getThen());
  Builder.CreateBr(MergeBB);
  ThenBB = Builder.GetInsertBlock();

  Fn->insert(Fn->end(), ElseBB);
  Builder.SetInsertPoint(ElseBB);
  llvm::Value *ElseV = emitExpr(E.getElse());
  Builder.CreateBr(MergeBB);
  ElseBB = Builder.GetInsertBlock();

  Fn->insert(Fn->end(), MergeBB);
  Builder.SetInsertPoint(MergeBB);
  llvm::PHINode *Phi =
      Builder.CreatePHI(llvm::Type::getDoubleTy(Ctx), 2, "ifresult");
  Phi->addIncoming(ThenV, ThenBB);
  Phi->addIncoming(ElseV, ElseBB);
  return Phi;
}

llvm::Value *CodeGen::emitFor(ForExpr &E) {
  llvm::Function *Fn = Builder.GetInsertBlock()->getParent();

  llvm::AllocaInst *Slot = createEntryAlloca(Fn, E.getVarName());
  llvm::Value *Start = emitExpr(E.getStart());
  Builder.CreateStore(Start, Slot);

  llvm::AllocaInst *Old = nullptr;
  auto It = NamedValues.find(E.getVarName());
  if (It != NamedValues.end())
    Old = It->second;
  NamedValues[E.getVarName()] = Slot;

  llvm::BasicBlock *CondBB = llvm::BasicBlock::Create(Ctx, "for.cond", Fn);
  llvm::BasicBlock *BodyBB = llvm::BasicBlock::Create(Ctx, "for.body", Fn);
  llvm::BasicBlock *AfterBB = llvm::BasicBlock::Create(Ctx, "for.end");
  Builder.CreateBr(CondBB);

  // The loop continues while the second clause evaluates to non-zero.
  Builder.SetInsertPoint(CondBB);
  llvm::Value *Cond = emitExpr(E.getEnd());
  Cond = Builder.CreateFCmpONE(
      Cond, llvm::ConstantFP::get(Ctx, llvm::APFloat(0.0)), "forcond");
  Builder.CreateCondBr(Cond, BodyBB, AfterBB);

  Builder.SetInsertPoint(BodyBB);
  emitExpr(E.getBody());
  llvm::Value *Step = E.getStep()
                          ? emitExpr(*E.getStep())
                          : llvm::ConstantFP::get(Ctx, llvm::APFloat(1.0));
  llvm::Value *Cur =
      Builder.CreateLoad(llvm::Type::getDoubleTy(Ctx), Slot, E.getVarName());
  llvm::Value *Next = Builder.CreateFAdd(Cur, Step, "nextvar");
  Builder.CreateStore(Next, Slot);
  Builder.CreateBr(CondBB);

  Fn->insert(Fn->end(), AfterBB);
  Builder.SetInsertPoint(AfterBB);

  if (Old)
    NamedValues[E.getVarName()] = Old;
  else
    NamedValues.erase(E.getVarName());

  return llvm::ConstantFP::get(Ctx, llvm::APFloat(0.0));
}

llvm::Value *CodeGen::emitVar(VarExpr &E) {
  llvm::Function *Fn = Builder.GetInsertBlock()->getParent();

  std::vector<std::pair<std::string, llvm::AllocaInst *>> Saved;
  for (const auto &Decl : E.getDecls()) {
    const std::string &Name = Decl.first;
    llvm::Value *Init = Decl.second
                            ? emitExpr(*Decl.second)
                            : llvm::ConstantFP::get(Ctx, llvm::APFloat(0.0));
    llvm::AllocaInst *Slot = createEntryAlloca(Fn, Name);
    Builder.CreateStore(Init, Slot);

    auto It = NamedValues.find(Name);
    Saved.emplace_back(Name, It == NamedValues.end() ? nullptr : It->second);
    NamedValues[Name] = Slot;
  }

  llvm::Value *Body = emitExpr(E.getBody());

  for (auto It = Saved.rbegin(); It != Saved.rend(); ++It) {
    if (It->second)
      NamedValues[It->first] = It->second;
    else
      NamedValues.erase(It->first);
  }
  return Body;
}

llvm::Value *CodeGen::emitGrad(GradExpr &E) {
  throw CodegenError("'grad' is not implemented yet", E.getLine(), E.getCol());
}

} // namespace kal

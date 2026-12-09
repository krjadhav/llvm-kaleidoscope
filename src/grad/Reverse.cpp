#include "../ast/BinaryExpr.h"
#include "../ast/CallExpr.h"
#include "../ast/GradExpr.h"
#include "../ast/NumberExpr.h"
#include "../ast/UnaryExpr.h"
#include "../ast/VariableExpr.h"
#include "../codegen/CodeGen.h"
#include "../codegen/CodegenError.h"

#include <set>

namespace kal {
namespace {
// Each tape entry records a primal value and the operands of its pullback.
// The tape exists during compilation. Only scalar operations reach the JIT.
using Index = size_t;
using Bindings = std::map<std::string, Index>;
struct Node {
  llvm::Value *Value;
  llvm::AllocaInst *Grad;
  char Op;
  Index Left, Right;
};

class Reverse {
public:
  Reverse(llvm::IRBuilder<> &Builder, const SymbolTables &Symbols)
      : B(Builder), Symbols(Symbols) {}

  Index append(llvm::Value *Value, char Op = 0, Index Left = 0,
               Index Right = 0) {
    auto &Entry = B.GetInsertBlock()->getParent()->getEntryBlock();
    llvm::IRBuilder<> Slots(&Entry, Entry.begin());
    auto *Grad = Slots.CreateAlloca(B.getDoubleTy(), nullptr, "adj");
    B.CreateStore(constant(0), Grad);
    Nodes.push_back({Value, Grad, Op, Left, Right});
    return Nodes.size() - 1;
  }

  Index trace(Expr &E, const Bindings &Vars) {
    switch (E.getKind()) {
    case Expr::Kind::Number:
      return append(constant(static_cast<NumberExpr &>(E).getValue()));
    case Expr::Kind::Variable: {
      auto It = Vars.find(static_cast<VariableExpr &>(E).getName());
      if (It != Vars.end())
        return It->second;
      break;
    }
    case Expr::Kind::Unary: {
      auto &U = static_cast<UnaryExpr &>(E);
      if (U.getOp() != "-" || Symbols.Protos->count("unary-"))
        break;
      auto X = trace(U.getOperand(), Vars);
      return append(B.CreateFNeg(Nodes[X].Value), 'n', X);
    }
    case Expr::Kind::Binary: {
      auto &Bin = static_cast<BinaryExpr &>(E);
      auto L = trace(Bin.getLHS(), Vars), R = trace(Bin.getRHS(), Vars);
      auto *X = Nodes[L].Value, *Y = Nodes[R].Value;
      if (Bin.getOp() == "+")
        return append(B.CreateFAdd(X, Y), '+', L, R);
      if (Bin.getOp() == "-")
        return append(B.CreateFSub(X, Y), '-', L, R);
      if (Bin.getOp() == "*")
        return append(B.CreateFMul(X, Y), '*', L, R);
      break;
    }
    case Expr::Kind::Call: {
      auto &Call = static_cast<CallExpr &>(E);
      auto Def = Symbols.Defs->find(Call.getCallee());
      if (Def == Symbols.Defs->end())
        throw CodegenError("grad cannot differentiate extern " +
                               Call.getCallee(),
                           E.getLine(), E.getCol());
      const auto &Names = Def->second->getPrototype().getArgs();
      if (Names.size() != Call.getArgs().size())
        throw CodegenError("wrong argument count in grad call", E.getLine(),
                           E.getCol());
      Bindings Inner;
      for (size_t I = 0; I < Names.size(); ++I)
        Inner[Names[I]] = trace(*Call.getArgs()[I], Vars);
      if (!Active.insert(Call.getCallee()).second)
        throw CodegenError("grad cannot expand recursive call to " +
                               Call.getCallee(),
                           E.getLine(), E.getCol());
      Index Result = trace(Def->second->getBody(), Inner);
      Active.erase(Call.getCallee());
      return Result;
    }
    default:
      break;
    }
    throw CodegenError("grad requires straight-line pure arithmetic (+, -, *); "
                       "unsupported expression",
                       E.getLine(), E.getCol());
  }

  llvm::Value *pullback(Index Output, Index Parameter) {
    B.CreateStore(constant(1), Nodes[Output].Grad);
    for (auto It = Nodes.rbegin(); It != Nodes.rend(); ++It) {
      if (!It->Op)
        continue;
      auto *Seed = load(*It);
      if (It->Op == '*') {
        accumulate(It->Left, B.CreateFMul(Seed, Nodes[It->Right].Value));
        accumulate(It->Right, B.CreateFMul(Seed, Nodes[It->Left].Value));
      } else if (It->Op == 'n') {
        accumulate(It->Left, B.CreateFNeg(Seed));
      } else {
        accumulate(It->Left, Seed);
        accumulate(It->Right, It->Op == '-' ? B.CreateFNeg(Seed) : Seed);
      }
    }
    return load(Nodes[Parameter]);
  }

private:
  llvm::Value *constant(double X) {
    return llvm::ConstantFP::get(B.getDoubleTy(), X);
  }
  llvm::Value *load(const Node &N) {
    return B.CreateLoad(B.getDoubleTy(), N.Grad);
  }
  void accumulate(Index I, llvm::Value *Delta) {
    auto &N = Nodes[I];
    B.CreateStore(B.CreateFAdd(load(N), Delta), N.Grad);
  }
  llvm::IRBuilder<> &B;
  const SymbolTables &Symbols;
  std::vector<Node> Nodes;
  std::set<std::string> Active;
};
} // namespace

llvm::Value *CodeGen::emitGrad(GradExpr &E) {
  auto It = Syms.Defs->find(E.getFuncName());
  if (It == Syms.Defs->end())
    throw CodegenError("grad requires a defined function: " + E.getFuncName(),
                       E.getLine(), E.getCol());
  auto &F = *It->second;
  auto &Names = F.getPrototype().getArgs();
  if (Names.empty() || Names.size() != E.getArgs().size())
    throw CodegenError("wrong argument count for grad", E.getLine(),
                       E.getCol());
  Reverse AD(Builder, Syms);
  Bindings Vars;
  for (size_t I = 0; I < Names.size(); ++I)
    Vars[Names[I]] = AD.append(emitExpr(*E.getArgs()[I]));
  auto Param =
      Vars.find(E.getParameter().empty() ? Names.front() : E.getParameter());
  if (Param == Vars.end())
    throw CodegenError("unknown grad parameter: " + E.getParameter(),
                       E.getLine(), E.getCol());
  return AD.pullback(AD.trace(F.getBody(), Vars), Param->second);
}
} // namespace kal

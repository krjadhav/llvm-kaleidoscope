#include "Printer.h"

#include "BinaryExpr.h"
#include "CallExpr.h"
#include "ForExpr.h"
#include "GradExpr.h"
#include "IfExpr.h"
#include "NumberExpr.h"
#include "UnaryExpr.h"
#include "VarExpr.h"
#include "VariableExpr.h"

#include <ostream>

namespace kal {

static void pad(std::ostream &OS, int Indent) {
  for (int I = 0; I < Indent; ++I)
    OS << "  ";
}

void dumpExpr(const Expr &E, std::ostream &OS, int Indent) {
  pad(OS, Indent);
  switch (E.getKind()) {
  case Expr::Kind::Number:
    OS << "Number " << static_cast<const NumberExpr &>(E).getValue() << '\n';
    break;
  case Expr::Kind::Variable:
    OS << "Variable " << static_cast<const VariableExpr &>(E).getName() << '\n';
    break;
  case Expr::Kind::Unary: {
    const auto &U = static_cast<const UnaryExpr &>(E);
    OS << "Unary '" << U.getOp() << "'\n";
    dumpExpr(U.getOperand(), OS, Indent + 1);
    break;
  }
  case Expr::Kind::Binary: {
    const auto &B = static_cast<const BinaryExpr &>(E);
    OS << "Binary '" << B.getOp() << "'\n";
    dumpExpr(B.getLHS(), OS, Indent + 1);
    dumpExpr(B.getRHS(), OS, Indent + 1);
    break;
  }
  case Expr::Kind::Call: {
    const auto &C = static_cast<const CallExpr &>(E);
    OS << "Call " << C.getCallee() << '\n';
    for (const auto &Arg : C.getArgs())
      dumpExpr(*Arg, OS, Indent + 1);
    break;
  }
  case Expr::Kind::If: {
    const auto &I = static_cast<const IfExpr &>(E);
    OS << "If\n";
    dumpExpr(I.getCond(), OS, Indent + 1);
    dumpExpr(I.getThen(), OS, Indent + 1);
    dumpExpr(I.getElse(), OS, Indent + 1);
    break;
  }
  case Expr::Kind::For: {
    const auto &F = static_cast<const ForExpr &>(E);
    OS << "For " << F.getVarName() << '\n';
    dumpExpr(F.getStart(), OS, Indent + 1);
    dumpExpr(F.getEnd(), OS, Indent + 1);
    if (F.getStep())
      dumpExpr(*F.getStep(), OS, Indent + 1);
    dumpExpr(F.getBody(), OS, Indent + 1);
    break;
  }
  case Expr::Kind::Var: {
    const auto &V = static_cast<const VarExpr &>(E);
    OS << "Var\n";
    for (const auto &D : V.getDecls()) {
      pad(OS, Indent + 1);
      OS << "Decl " << D.first << '\n';
      if (D.second)
        dumpExpr(*D.second, OS, Indent + 2);
    }
    dumpExpr(V.getBody(), OS, Indent + 1);
    break;
  }
  case Expr::Kind::Grad: {
    const auto &G = static_cast<const GradExpr &>(E);
    OS << "Grad " << G.getFuncName() << '\n';
    for (const auto &Arg : G.getArgs())
      dumpExpr(*Arg, OS, Indent + 1);
    break;
  }
  }
}

void dumpPrototype(const Prototype &P, std::ostream &OS) {
  OS << "Prototype " << P.getName() << "(";
  for (size_t I = 0; I < P.getNumArgs(); ++I) {
    if (I)
      OS << ", ";
    OS << P.getArgs()[I];
  }
  OS << ")";
  if (P.isBinaryOp())
    OS << " [binary '" << P.getOperator() << "' prec "
       << P.getBinaryPrecedence() << "]";
  else if (P.isUnaryOp())
    OS << " [unary '" << P.getOperator() << "']";
  OS << '\n';
}

void dumpFunction(const Function &F, std::ostream &OS) {
  dumpPrototype(F.getPrototype(), OS);
  dumpExpr(F.getBody(), OS, 1);
}

} // namespace kal

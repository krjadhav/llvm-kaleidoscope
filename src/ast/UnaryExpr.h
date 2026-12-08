#pragma once

#include "Expr.h"

#include <memory>
#include <string>

namespace kal {

class UnaryExpr final : public Expr {
public:
  UnaryExpr(std::string Op, std::unique_ptr<Expr> Operand, int Line, int Col)
      : Expr(Kind::Unary, Line, Col), Op(std::move(Op)),
        Operand(std::move(Operand)) {}

  const std::string &getOp() const { return Op; }
  Expr &getOperand() const { return *Operand; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::Unary; }

private:
  std::string Op;
  std::unique_ptr<Expr> Operand;
};

} // namespace kal

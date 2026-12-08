#pragma once

#include "Expr.h"

#include <memory>
#include <string>

namespace kal {

class BinaryExpr final : public Expr {
public:
  BinaryExpr(std::string Op, std::unique_ptr<Expr> LHS, std::unique_ptr<Expr> RHS,
             int Line, int Col)
      : Expr(Kind::Binary, Line, Col), Op(std::move(Op)), LHS(std::move(LHS)),
        RHS(std::move(RHS)) {}

  const std::string &getOp() const { return Op; }
  Expr &getLHS() const { return *LHS; }
  Expr &getRHS() const { return *RHS; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::Binary; }

private:
  std::string Op;
  std::unique_ptr<Expr> LHS;
  std::unique_ptr<Expr> RHS;
};

} // namespace kal

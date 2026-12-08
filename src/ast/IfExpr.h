#pragma once

#include "Expr.h"

#include <memory>

namespace kal {

class IfExpr final : public Expr {
public:
  IfExpr(std::unique_ptr<Expr> Cond, std::unique_ptr<Expr> Then,
         std::unique_ptr<Expr> Else, int Line, int Col)
      : Expr(Kind::If, Line, Col), Cond(std::move(Cond)),
        Then(std::move(Then)), Else(std::move(Else)) {}

  Expr &getCond() const { return *Cond; }
  Expr &getThen() const { return *Then; }
  Expr &getElse() const { return *Else; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::If; }

private:
  std::unique_ptr<Expr> Cond;
  std::unique_ptr<Expr> Then;
  std::unique_ptr<Expr> Else;
};

} // namespace kal

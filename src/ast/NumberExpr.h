#pragma once

#include "Expr.h"

namespace kal {

class NumberExpr final : public Expr {
public:
  NumberExpr(double Value, int Line, int Col)
      : Expr(Kind::Number, Line, Col), Value(Value) {}

  double getValue() const { return Value; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::Number; }

private:
  double Value;
};

} // namespace kal

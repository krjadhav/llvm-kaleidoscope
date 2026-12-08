#pragma once

#include "Expr.h"

#include <string>

namespace kal {

class VariableExpr final : public Expr {
public:
  VariableExpr(std::string Name, int Line, int Col)
      : Expr(Kind::Variable, Line, Col), Name(std::move(Name)) {}

  const std::string &getName() const { return Name; }

  static bool classof(const Expr *E) {
    return E->getKind() == Kind::Variable;
  }

private:
  std::string Name;
};

} // namespace kal

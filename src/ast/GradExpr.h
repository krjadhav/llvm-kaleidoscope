#pragma once

#include "Expr.h"

#include <memory>
#include <string>
#include <vector>

namespace kal {

// `grad f(a, b, ...)` — the derivative of f with respect to its first
// parameter, evaluated at the given arguments. Codegen synthesizes (and
// memoizes) an adjoint function `f_grad` next to the primal.
class GradExpr final : public Expr {
public:
  GradExpr(std::string FuncName, std::vector<std::unique_ptr<Expr>> Args,
           int Line, int Col)
      : Expr(Kind::Grad, Line, Col), FuncName(std::move(FuncName)),
        Args(std::move(Args)) {}

  const std::string &getFuncName() const { return FuncName; }
  const std::vector<std::unique_ptr<Expr>> &getArgs() const { return Args; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::Grad; }

private:
  std::string FuncName;
  std::vector<std::unique_ptr<Expr>> Args;
};

} // namespace kal

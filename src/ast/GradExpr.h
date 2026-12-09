#pragma once

#include "Expr.h"

#include <memory>
#include <string>
#include <vector>

namespace kal {

// `grad f(a, b, ...)` — the derivative of f with respect to its first
// parameter, evaluated at the given arguments. A named partial uses `grad(y)
// f(...)`.
class GradExpr final : public Expr {
public:
  GradExpr(std::string FuncName, std::vector<std::unique_ptr<Expr>> Args,
           int Line, int Col, std::string Parameter = {})
      : Expr(Kind::Grad, Line, Col), FuncName(std::move(FuncName)),
        Args(std::move(Args)), Parameter(std::move(Parameter)) {}

  const std::string &getFuncName() const { return FuncName; }
  const std::vector<std::unique_ptr<Expr>> &getArgs() const { return Args; }

  const std::string &getParameter() const { return Parameter; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::Grad; }

private:
  std::string FuncName;
  std::vector<std::unique_ptr<Expr>> Args;
  std::string Parameter;
};

} // namespace kal

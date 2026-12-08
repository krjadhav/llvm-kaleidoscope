#pragma once

#include "Expr.h"

#include <memory>
#include <string>
#include <vector>

namespace kal {

class CallExpr final : public Expr {
public:
  CallExpr(std::string Callee, std::vector<std::unique_ptr<Expr>> Args, int Line,
           int Col)
      : Expr(Kind::Call, Line, Col), Callee(std::move(Callee)),
        Args(std::move(Args)) {}

  const std::string &getCallee() const { return Callee; }
  const std::vector<std::unique_ptr<Expr>> &getArgs() const { return Args; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::Call; }

private:
  std::string Callee;
  std::vector<std::unique_ptr<Expr>> Args;
};

} // namespace kal

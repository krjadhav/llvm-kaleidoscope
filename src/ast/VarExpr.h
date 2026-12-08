#pragma once

#include "Expr.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace kal {

// `var a = 1, b = 2 in body` — mutable local bindings scoped to Body.
class VarExpr final : public Expr {
public:
  using Decl = std::pair<std::string, std::unique_ptr<Expr>>;

  VarExpr(std::vector<Decl> Decls, std::unique_ptr<Expr> Body, int Line, int Col)
      : Expr(Kind::Var, Line, Col), Decls(std::move(Decls)),
        Body(std::move(Body)) {}

  const std::vector<Decl> &getDecls() const { return Decls; }
  Expr &getBody() const { return *Body; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::Var; }

private:
  std::vector<Decl> Decls;
  std::unique_ptr<Expr> Body;
};

} // namespace kal

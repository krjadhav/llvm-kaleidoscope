#pragma once

#include "Expr.h"

#include <memory>
#include <string>

namespace kal {

class ForExpr final : public Expr {
public:
  ForExpr(std::string VarName, std::unique_ptr<Expr> Start, std::unique_ptr<Expr> End,
          std::unique_ptr<Expr> Step, std::unique_ptr<Expr> Body, int Line,
          int Col)
      : Expr(Kind::For, Line, Col), VarName(std::move(VarName)),
        Start(std::move(Start)), End(std::move(End)), Step(std::move(Step)),
        Body(std::move(Body)) {}

  const std::string &getVarName() const { return VarName; }
  Expr &getStart() const { return *Start; }
  Expr &getEnd() const { return *End; }
  // Null when the loop has no explicit step; the codegen uses 1.0.
  Expr *getStep() const { return Step.get(); }
  Expr &getBody() const { return *Body; }

  static bool classof(const Expr *E) { return E->getKind() == Kind::For; }

private:
  std::string VarName;
  std::unique_ptr<Expr> Start;
  std::unique_ptr<Expr> End;
  std::unique_ptr<Expr> Step;
  std::unique_ptr<Expr> Body;
};

} // namespace kal

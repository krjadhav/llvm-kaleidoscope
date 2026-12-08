#pragma once

namespace kal {

// Base class of every expression node. Uses LLVM-style RTTI: a Kind tag plus
// static classof() on each subclass, so passes can switch on getKind() and
// downcast without dynamic_cast.
class Expr {
public:
  enum class Kind { Number, Variable, Unary, Binary, Call, If, For, Var, Grad };

  Expr(Kind K, int Line, int Col) : K(K), Line(Line), Col(Col) {}
  virtual ~Expr() = default;

  Kind getKind() const { return K; }
  int getLine() const { return Line; }
  int getCol() const { return Col; }

private:
  Kind K;
  int Line;
  int Col;
};

} // namespace kal

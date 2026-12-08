#pragma once

#include "Expr.h"
#include "Prototype.h"

#include <memory>

namespace kal {

class Function {
public:
  Function(Prototype Proto, std::unique_ptr<Expr> Body)
      : Proto(std::move(Proto)), Body(std::move(Body)) {}

  const Prototype &getPrototype() const { return Proto; }
  Expr &getBody() const { return *Body; }

private:
  Prototype Proto;
  std::unique_ptr<Expr> Body;
};

} // namespace kal

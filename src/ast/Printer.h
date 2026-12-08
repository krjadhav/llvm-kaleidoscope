#pragma once

#include "Expr.h"
#include "Function.h"
#include "Prototype.h"

#include <iosfwd>

namespace kal {

// Indented-tree dump of the AST, used by the `--ast` driver flag and tests.
void dumpExpr(const Expr &E, std::ostream &OS, int Indent = 0);
void dumpPrototype(const Prototype &P, std::ostream &OS);
void dumpFunction(const Function &F, std::ostream &OS);

} // namespace kal

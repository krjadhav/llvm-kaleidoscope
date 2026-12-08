#pragma once

#include "../ast/Expr.h"
#include "../ast/Function.h"
#include "../ast/Prototype.h"
#include "../codegen/CodeGen.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace kal {

// Owns everything parsed so far and maintains the raw-pointer symbol views
// that CodeGen consults. std::map node stability keeps the raw pointers
// valid as the program grows between REPL lines.
struct Program {
  std::map<std::string, std::unique_ptr<Prototype>> ProtosOwned;
  std::map<std::string, std::unique_ptr<Function>> DefsOwned;
  std::vector<std::unique_ptr<Expr>> TopExprs;

  std::map<std::string, const Prototype *> Protos;
  std::map<std::string, Function *> Defs;

  void addExtern(std::unique_ptr<Prototype> P) {
    Protos[P->getName()] = P.get();
    ProtosOwned[P->getName()] = std::move(P);
  }

  void addFunction(std::unique_ptr<Function> F) {
    const std::string &Name = F->getPrototype().getName();
    Protos[Name] = &F->getPrototype();
    Defs[Name] = F.get();
    ProtosOwned.erase(Name);
    DefsOwned[Name] = std::move(F);
  }

  void addTopExpr(std::unique_ptr<Expr> E) {
    TopExprs.push_back(std::move(E));
  }

  SymbolTables tables() const { return SymbolTables{&Protos, &Defs}; }
};

} // namespace kal

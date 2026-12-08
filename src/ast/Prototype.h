#pragma once

#include <string>
#include <utility>
#include <vector>

namespace kal {

// A function signature. Operator definitions reuse this with OpKind set and
// Name mangled to "binary<op>" / "unary<op>".
class Prototype {
public:
  enum class OpKind { None, Unary, Binary };

  Prototype(std::string Name, std::vector<std::string> Args, int Line, int Col,
            OpKind Kind = OpKind::None, std::string Op = "",
            int Precedence = 0)
      : Name(std::move(Name)), Args(std::move(Args)), Line(Line), Col(Col),
        Kind(Kind), Op(std::move(Op)), Precedence(Precedence) {}

  const std::string &getName() const { return Name; }
  const std::vector<std::string> &getArgs() const { return Args; }
  size_t getNumArgs() const { return Args.size(); }
  int getLine() const { return Line; }
  int getCol() const { return Col; }

  bool isOperator() const { return Kind != OpKind::None; }
  bool isBinaryOp() const { return Kind == OpKind::Binary; }
  bool isUnaryOp() const { return Kind == OpKind::Unary; }
  const std::string &getOperator() const { return Op; }
  int getBinaryPrecedence() const { return Precedence; }

private:
  std::string Name;
  std::vector<std::string> Args;
  int Line;
  int Col;
  OpKind Kind;
  std::string Op;
  int Precedence;
};

} // namespace kal

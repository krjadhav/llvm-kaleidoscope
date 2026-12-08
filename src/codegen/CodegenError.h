#pragma once

#include <stdexcept>
#include <string>

namespace kal {

// Thrown when a well-formed AST cannot be lowered (unknown name, arity
// mismatch, unsupported construct, ...). The driver prints and recovers.
class CodegenError : public std::runtime_error {
public:
  CodegenError(const std::string &Msg, int Line, int Col)
      : std::runtime_error(Msg), Line(Line), Col(Col) {}

  int getLine() const { return Line; }
  int getCol() const { return Col; }

private:
  int Line;
  int Col;
};

} // namespace kal

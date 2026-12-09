#pragma once

#include "Token.h"

#include <string_view>

namespace kal {

// Hand-written lexer for the Kaleidoscope grammar. Produces one Token at a
// time from an immutable source buffer owned by the caller.
class Lexer {
public:
  explicit Lexer(std::string_view Source) : Src(Source) {}

  Token next();

  int getLine() const { return Line; }
  int getCol() const { return Col; }
  size_t getPos() const { return Pos; }

private:
  Token makeToken(TokenKind Kind, int StartLine, int StartCol, size_t StartPos);
  Token lexIdentifier(int StartLine, int StartCol, size_t StartPos);
  Token lexNumber(int StartLine, int StartCol, size_t StartPos);

  char peek() const { return Pos < Src.size() ? Src[Pos] : '\0'; }
  char advance();

  std::string_view Src;
  size_t Pos = 0;
  int Line = 1;
  int Col = 1;
};

} // namespace kal

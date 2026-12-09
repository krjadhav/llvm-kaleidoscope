#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace kal {

enum class TokenKind {
  Eof,
  Error,

  // Keywords.
  Def,
  Extern,
  If,
  Then,
  Else,
  For,
  In,
  Binary,
  Unary,
  Var,
  Grad,

  // Literals and names.
  Identifier,
  Number,

  // Punctuation and operators (single characters).
  LParen,
  RParen,
  Comma,
  Semicolon,
  Assign,
  Lt,
  Gt,
  Plus,
  Minus,
  Star,
  Slash,
  Percent,
  Colon,
  Bang,
  Amp,
  Pipe,
};

struct Token {
  TokenKind Kind = TokenKind::Eof;
  std::string Text;      // Identifier spelling or operator character.
  double Number = 0.0;   // Value when Kind == Number.
  int Line = 1;
  int Col = 1;
  size_t Offset = 0;     // Byte offset of the token start in the source.
};

bool isOperatorChar(char C);

} // namespace kal

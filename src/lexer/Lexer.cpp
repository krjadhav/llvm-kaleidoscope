#include "Lexer.h"

#include <cctype>
#include <cstdlib>
#include <unordered_map>

namespace kal {

bool isOperatorChar(char C) {
  switch (C) {
  case '=':
  case '<':
  case '>':
  case '+':
  case '-':
  case '*':
  case '/':
  case '%':
  case ':':
  case '!':
  case '&':
  case '|':
    return true;
  default:
    return false;
  }
}

char Lexer::advance() {
  char C = Src[Pos++];
  if (C == '\n') {
    ++Line;
    Col = 1;
  } else {
    ++Col;
  }
  return C;
}

Token Lexer::makeToken(TokenKind Kind, int StartLine, int StartCol,
                       size_t StartPos) {
  Token T;
  T.Kind = Kind;
  T.Line = StartLine;
  T.Col = StartCol;
  T.Offset = StartPos;
  return T;
}

Token Lexer::lexIdentifier(int StartLine, int StartCol, size_t StartPos) {
  size_t Start = Pos;
  while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_')
    advance();
  std::string Word(Src.substr(Start, Pos - Start));

  static const std::unordered_map<std::string, TokenKind> Keywords = {
      {"def", TokenKind::Def},     {"extern", TokenKind::Extern},
      {"if", TokenKind::If},       {"then", TokenKind::Then},
      {"else", TokenKind::Else},   {"for", TokenKind::For},
      {"in", TokenKind::In},       {"binary", TokenKind::Binary},
      {"unary", TokenKind::Unary}, {"var", TokenKind::Var},
      {"grad", TokenKind::Grad},
  };

  Token T = makeToken(TokenKind::Identifier, StartLine, StartCol, StartPos);
  auto It = Keywords.find(Word);
  if (It != Keywords.end())
    T.Kind = It->second;
  T.Text = std::move(Word);
  return T;
}

Token Lexer::lexNumber(int StartLine, int StartCol, size_t StartPos) {
  size_t Start = Pos;
  while (std::isdigit(static_cast<unsigned char>(peek())) || peek() == '.')
    advance();
  Token T = makeToken(TokenKind::Number, StartLine, StartCol, StartPos);
  T.Text = std::string(Src.substr(Start, Pos - Start));
  T.Number = std::strtod(T.Text.c_str(), nullptr);
  return T;
}

Token Lexer::next() {
  // Skip whitespace and '#' line comments.
  for (;;) {
    while (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n')
      advance();
    if (peek() == '#') {
      while (peek() != '\n' && peek() != '\0')
        advance();
      continue;
    }
    break;
  }

  int StartLine = Line;
  int StartCol = Col;
  size_t StartPos = Pos;
  char C = peek();

  if (C == '\0')
    return makeToken(TokenKind::Eof, StartLine, StartCol, StartPos);

  if (std::isalpha(static_cast<unsigned char>(C)) || C == '_')
    return lexIdentifier(StartLine, StartCol, StartPos);

  if (std::isdigit(static_cast<unsigned char>(C)) || C == '.')
    return lexNumber(StartLine, StartCol, StartPos);

  advance();
  TokenKind Kind = TokenKind::Error;
  switch (C) {
  case '(':
    Kind = TokenKind::LParen;
    break;
  case ')':
    Kind = TokenKind::RParen;
    break;
  case ',':
    Kind = TokenKind::Comma;
    break;
  case ';':
    Kind = TokenKind::Semicolon;
    break;
  case '=':
    Kind = TokenKind::Assign;
    break;
  case '<':
    Kind = TokenKind::Lt;
    break;
  case '>':
    Kind = TokenKind::Gt;
    break;
  case '+':
    Kind = TokenKind::Plus;
    break;
  case '-':
    Kind = TokenKind::Minus;
    break;
  case '*':
    Kind = TokenKind::Star;
    break;
  case '/':
    Kind = TokenKind::Slash;
    break;
  case '%':
    Kind = TokenKind::Percent;
    break;
  case ':':
    Kind = TokenKind::Colon;
    break;
  case '!':
    Kind = TokenKind::Bang;
    break;
  case '&':
    Kind = TokenKind::Amp;
    break;
  case '|':
    Kind = TokenKind::Pipe;
    break;
  default:
    break;
  }
  Token T = makeToken(Kind, StartLine, StartCol, StartPos);
  T.Text = std::string(1, C);
  return T;
}

} // namespace kal

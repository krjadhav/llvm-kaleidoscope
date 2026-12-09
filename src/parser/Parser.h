#pragma once

#include "../ast/Expr.h"
#include "../ast/Function.h"
#include "../ast/Prototype.h"
#include "../lexer/Lexer.h"
#include "../lexer/Token.h"

#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace kal {

// Thrown on any syntax error. AtEof marks "ran out of input", which the REPL
// uses to keep reading lines instead of reporting an error.
class ParseError : public std::runtime_error {
public:
  ParseError(const std::string &Msg, int Line, int Col, bool AtEof)
      : std::runtime_error(Msg), Line(Line), Col(Col), AtEof(AtEof) {}

  int getLine() const { return Line; }
  int getCol() const { return Col; }
  bool atEof() const { return AtEof; }

private:
  int Line;
  int Col;
  bool AtEof;
};

// Operator precedence table shared across parser invocations so that
// `def binary : 1 ...` in one REPL line affects parsing of later lines.
using PrecedenceTable = std::map<std::string, int>;

PrecedenceTable defaultPrecedenceTable();

// Recursive-descent parser producing the typed AST. One Parser instance per
// input chunk; the precedence table outlives it.
class Parser {
public:
  Parser(std::string_view Source, PrecedenceTable &Precedence);

  bool atEnd();
  TokenKind peekKind();
  void skipSemicolons();

  // Byte offset of the next unconsumed token; the REPL uses this to keep
  // only the unparsed tail of its input buffer.
  size_t offset();

  std::unique_ptr<Expr> parseExpression();
  std::unique_ptr<Prototype> parseExternDecl();
  std::unique_ptr<Function> parseFunctionDef();

private:
  Token next();
  const Token &cur();
  bool accept(TokenKind Kind);
  Token expect(TokenKind Kind, const std::string &What);
  [[noreturn]] void fail(const std::string &Msg, const Token &At);

  std::unique_ptr<Prototype> parsePrototype();
  std::unique_ptr<Expr> parsePrimary();
  std::unique_ptr<Expr> parseBinOpRHS(int ExprPrec, std::unique_ptr<Expr> LHS);
  std::unique_ptr<Expr> parseParen();
  std::unique_ptr<Expr> parseIdentifier();
  std::unique_ptr<Expr> parseIf();
  std::unique_ptr<Expr> parseFor();
  std::unique_ptr<Expr> parseVar();
  std::unique_ptr<Expr> parseGrad();
  std::unique_ptr<Expr> parseUnaryOrPrimary();

  int getPrecedence(const std::string &Op) const;

  Lexer Lex;
  PrecedenceTable &Precedence;
  Token Cur;
  bool HasCur = false;
};

} // namespace kal

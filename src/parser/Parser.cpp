#include "Parser.h"

#include "../ast/BinaryExpr.h"
#include "../ast/CallExpr.h"
#include "../ast/ForExpr.h"
#include "../ast/GradExpr.h"
#include "../ast/IfExpr.h"
#include "../ast/NumberExpr.h"
#include "../ast/UnaryExpr.h"
#include "../ast/VarExpr.h"
#include "../ast/VariableExpr.h"

#include <sstream>
#include <utility>

namespace kal {

PrecedenceTable defaultPrecedenceTable() {
  return {{"=", 2}, {"<", 10}, {">", 10}, {"+", 20}, {"-", 20},
          {"*", 40}, {"/", 40}, {"%", 40}};
}

static bool isOperatorToken(TokenKind Kind) {
  switch (Kind) {
  case TokenKind::Assign:
  case TokenKind::Lt:
  case TokenKind::Gt:
  case TokenKind::Plus:
  case TokenKind::Minus:
  case TokenKind::Star:
  case TokenKind::Slash:
  case TokenKind::Percent:
  case TokenKind::Colon:
  case TokenKind::Bang:
  case TokenKind::Amp:
  case TokenKind::Pipe:
    return true;
  default:
    return false;
  }
}

Parser::Parser(std::string_view Source, PrecedenceTable &Precedence)
    : Lex(Source), Precedence(Precedence) {}

Token Parser::next() {
  if (HasCur) {
    HasCur = false;
    return Cur;
  }
  return Lex.next();
}

const Token &Parser::cur() {
  if (!HasCur) {
    Cur = Lex.next();
    HasCur = true;
  }
  return Cur;
}

bool Parser::accept(TokenKind Kind) {
  if (cur().Kind != Kind)
    return false;
  next();
  return true;
}

Token Parser::expect(TokenKind Kind, const std::string &What) {
  Token T = cur();
  if (T.Kind != Kind)
    fail("expected " + What, T);
  return next();
}

[[noreturn]] void Parser::fail(const std::string &Msg, const Token &At) {
  std::ostringstream OS;
  OS << Msg << " at line " << At.Line << ", col " << At.Col;
  if (At.Kind == TokenKind::Eof)
    OS << " (unexpected end of input)";
  else if (!At.Text.empty())
    OS << " (got '" << At.Text << "')";
  throw ParseError(OS.str(), At.Line, At.Col, At.Kind == TokenKind::Eof);
}

bool Parser::atEnd() { return peekKind() == TokenKind::Eof; }

TokenKind Parser::peekKind() { return cur().Kind; }

void Parser::skipSemicolons() {
  while (accept(TokenKind::Semicolon))
    ;
}

size_t Parser::offset() {
  if (HasCur)
    return Cur.Offset;
  return Lex.getPos();
}

int Parser::getPrecedence(const std::string &Op) const {
  auto It = Precedence.find(Op);
  if (It != Precedence.end())
    return It->second;
  return 30; // Undeclared user operator: moderate default binding.
}

std::unique_ptr<Expr> Parser::parseExpression() {
  auto LHS = parseUnaryOrPrimary();
  return parseBinOpRHS(0, std::move(LHS));
}

std::unique_ptr<Expr> Parser::parseBinOpRHS(int ExprPrec,
                                            std::unique_ptr<Expr> LHS) {
  for (;;) {
    Token OpTok = cur();
    if (!isOperatorToken(OpTok.Kind))
      return LHS;
    int TokPrec = getPrecedence(OpTok.Text);
    if (TokPrec < ExprPrec)
      return LHS;

    next(); // Consume the operator.
    auto RHS = parseUnaryOrPrimary();

    // Left-associative, except assignment which chains to the right.
    bool RightAssoc = OpTok.Text == "=";
    int NextPrec = -1;
    if (isOperatorToken(cur().Kind))
      NextPrec = getPrecedence(cur().Text);
    if (TokPrec < NextPrec || (RightAssoc && TokPrec == NextPrec))
      RHS = parseBinOpRHS(TokPrec + (RightAssoc ? 0 : 1), std::move(RHS));

    LHS = std::make_unique<BinaryExpr>(OpTok.Text, std::move(LHS),
                                       std::move(RHS), OpTok.Line, OpTok.Col);
  }
}

std::unique_ptr<Expr> Parser::parseUnaryOrPrimary() {
  Token T = cur();
  if (!isOperatorToken(T.Kind))
    return parsePrimary();
  next();
  auto Operand = parseUnaryOrPrimary();
  return std::make_unique<UnaryExpr>(T.Text, std::move(Operand), T.Line,
                                     T.Col);
}

std::unique_ptr<Expr> Parser::parsePrimary() {
  Token T = cur();
  switch (T.Kind) {
  case TokenKind::Number:
    next();
    return std::make_unique<NumberExpr>(T.Number, T.Line, T.Col);
  case TokenKind::Identifier:
    return parseIdentifier();
  case TokenKind::LParen:
    return parseParen();
  case TokenKind::If:
    return parseIf();
  case TokenKind::For:
    return parseFor();
  case TokenKind::Var:
    return parseVar();
  case TokenKind::Grad:
    return parseGrad();
  default:
    fail("expected expression", T);
  }
}

std::unique_ptr<Expr> Parser::parseIdentifier() {
  Token Name = expect(TokenKind::Identifier, "identifier");
  if (!accept(TokenKind::LParen))
    return std::make_unique<VariableExpr>(Name.Text, Name.Line, Name.Col);

  std::vector<std::unique_ptr<Expr>> Args;
  if (cur().Kind != TokenKind::RParen) {
    for (;;) {
      Args.push_back(parseExpression());
      if (!accept(TokenKind::Comma))
        break;
    }
  }
  Token Close = expect(TokenKind::RParen, "')'");
  return std::make_unique<CallExpr>(Name.Text, std::move(Args), Name.Line,
                                    Close.Col);
}

std::unique_ptr<Expr> Parser::parseParen() {
  Token Open = expect(TokenKind::LParen, "'('");
  auto E = parseExpression();
  expect(TokenKind::RParen, "')'");
  (void)Open;
  return E;
}

std::unique_ptr<Expr> Parser::parseIf() {
  Token IfTok = expect(TokenKind::If, "'if'");
  auto Cond = parseExpression();
  expect(TokenKind::Then, "'then'");
  auto Then = parseExpression();
  expect(TokenKind::Else, "'else'");
  auto Else = parseExpression();
  return std::make_unique<IfExpr>(std::move(Cond), std::move(Then),
                                  std::move(Else), IfTok.Line, IfTok.Col);
}

std::unique_ptr<Expr> Parser::parseFor() {
  Token ForTok = expect(TokenKind::For, "'for'");
  Token Name = expect(TokenKind::Identifier, "loop variable");
  expect(TokenKind::Assign, "'='");
  auto Start = parseExpression();
  expect(TokenKind::Comma, "','");
  auto End = parseExpression();
  std::unique_ptr<Expr> Step;
  if (accept(TokenKind::Comma))
    Step = parseExpression();
  expect(TokenKind::In, "'in'");
  auto Body = parseExpression();
  return std::make_unique<ForExpr>(Name.Text, std::move(Start),
                                   std::move(End), std::move(Step),
                                   std::move(Body), ForTok.Line, ForTok.Col);
}

std::unique_ptr<Expr> Parser::parseVar() {
  Token VarTok = expect(TokenKind::Var, "'var'");
  std::vector<VarExpr::Decl> Decls;
  for (;;) {
    Token Name = expect(TokenKind::Identifier, "variable name");
    std::unique_ptr<Expr> Init;
    if (accept(TokenKind::Assign))
      Init = parseExpression();
    Decls.emplace_back(Name.Text, std::move(Init));
    if (!accept(TokenKind::Comma))
      break;
  }
  expect(TokenKind::In, "'in'");
  auto Body = parseExpression();
  return std::make_unique<VarExpr>(std::move(Decls), std::move(Body),
                                   VarTok.Line, VarTok.Col);
}

std::unique_ptr<Expr> Parser::parseGrad() {
  Token GradTok = expect(TokenKind::Grad, "'grad'");
  std::string Parameter;
  if (accept(TokenKind::LParen)) {
    Parameter = expect(TokenKind::Identifier, "gradient parameter").Text;
    expect(TokenKind::RParen, "')'");
  }
  Token Name = expect(TokenKind::Identifier, "function name after 'grad'");
  expect(TokenKind::LParen, "'('");
  std::vector<std::unique_ptr<Expr>> Args;
  if (cur().Kind != TokenKind::RParen) {
    for (;;) {
      Args.push_back(parseExpression());
      if (!accept(TokenKind::Comma))
        break;
    }
  }
  expect(TokenKind::RParen, "')'");
  return std::make_unique<GradExpr>(Name.Text, std::move(Args), GradTok.Line,
                                    GradTok.Col, std::move(Parameter));
}

std::unique_ptr<Prototype> Parser::parsePrototype() {
  if (accept(TokenKind::Binary)) {
    Token OpTok = cur();
    if (!isOperatorToken(OpTok.Kind))
      fail("expected operator character after 'binary'", OpTok);
    next();
    int Prec = 30;
    if (cur().Kind == TokenKind::Number) {
      Prec = static_cast<int>(cur().Number);
      next();
    }
    expect(TokenKind::LParen, "'('");
    Token A1 = expect(TokenKind::Identifier, "parameter name");
    expect(TokenKind::Comma, "','");
    Token A2 = expect(TokenKind::Identifier, "parameter name");
    expect(TokenKind::RParen, "')'");
    Precedence[OpTok.Text] = Prec;
    return std::make_unique<Prototype>(
        "binary" + OpTok.Text, std::vector<std::string>{A1.Text, A2.Text},
        OpTok.Line, OpTok.Col, Prototype::OpKind::Binary, OpTok.Text, Prec);
  }

  if (accept(TokenKind::Unary)) {
    Token OpTok = cur();
    if (!isOperatorToken(OpTok.Kind))
      fail("expected operator character after 'unary'", OpTok);
    next();
    expect(TokenKind::LParen, "'('");
    Token A1 = expect(TokenKind::Identifier, "parameter name");
    expect(TokenKind::RParen, "')'");
    return std::make_unique<Prototype>(
        "unary" + OpTok.Text, std::vector<std::string>{A1.Text}, OpTok.Line,
        OpTok.Col, Prototype::OpKind::Unary, OpTok.Text);
  }

  Token Name = expect(TokenKind::Identifier, "function name");
  expect(TokenKind::LParen, "'('");
  std::vector<std::string> Args;
  if (cur().Kind != TokenKind::RParen) {
    for (;;) {
      Args.push_back(expect(TokenKind::Identifier, "parameter name").Text);
      if (!accept(TokenKind::Comma))
        break;
    }
  }
  expect(TokenKind::RParen, "')'");
  return std::make_unique<Prototype>(Name.Text, std::move(Args), Name.Line,
                                     Name.Col);
}

std::unique_ptr<Prototype> Parser::parseExternDecl() {
  expect(TokenKind::Extern, "'extern'");
  return parsePrototype();
}

std::unique_ptr<Function> Parser::parseFunctionDef() {
  expect(TokenKind::Def, "'def'");
  auto Proto = parsePrototype();
  auto Body = parseExpression();
  return std::make_unique<Function>(std::move(*Proto), std::move(Body));
}

} // namespace kal

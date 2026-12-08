#include "../ast/Printer.h"
#include "../parser/Parser.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#ifndef KAL_VERSION
#define KAL_VERSION "0.0.0"
#endif

static std::string readAll(std::istream &In) {
  std::ostringstream SS;
  SS << In.rdbuf();
  return SS.str();
}

static int dumpAst(const std::string &Source) {
  kal::PrecedenceTable Precedence = kal::defaultPrecedenceTable();
  kal::Parser P(Source, Precedence);
  try {
    while (!P.atEnd()) {
      P.skipSemicolons();
      if (P.atEnd())
        break;
      switch (P.peekKind()) {
      case kal::TokenKind::Def:
        kal::dumpFunction(*P.parseFunctionDef(), std::cout);
        break;
      case kal::TokenKind::Extern:
        kal::dumpPrototype(*P.parseExternDecl(), std::cout);
        break;
      default:
        kal::dumpExpr(*P.parseExpression(), std::cout);
        break;
      }
    }
  } catch (const kal::ParseError &E) {
    std::cerr << "parse error: " << E.what() << '\n';
    return 1;
  }
  return 0;
}

int main(int argc, char **argv) {
  bool Ast = false;
  std::string Input;

  for (int I = 1; I < argc; ++I) {
    std::string Arg = argv[I];
    if (Arg == "--ast")
      Ast = true;
    else if (Arg == "--version") {
      std::printf("kaleidoscope %s\n", KAL_VERSION);
      return 0;
    } else if (Arg == "-") {
      Input.clear();
    } else if (!Arg.empty() && Arg[0] == '-') {
      std::cerr << "unknown flag: " << Arg << '\n';
      return 2;
    } else {
      Input = Arg;
    }
  }

  if (Ast) {
    if (Input.empty())
      return dumpAst(readAll(std::cin));
    std::ifstream F(Input);
    if (!F) {
      std::cerr << "cannot open " << Input << '\n';
      return 2;
    }
    return dumpAst(readAll(F));
  }

  std::fprintf(stderr,
               "kaleidoscope %s: no action given (try --ast, or --version)\n",
               KAL_VERSION);
  return 2;
}

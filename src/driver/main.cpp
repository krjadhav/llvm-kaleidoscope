#include "../ast/Printer.h"
#include "../codegen/CodeGen.h"
#include "../codegen/CodegenError.h"
#include "../codegen/Optimizer.h"
#include "../parser/Parser.h"
#include "Program.h"
#include "Repl.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/FileUtilities.h>
#include <llvm/Support/Program.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Host.h>

#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#ifndef KAL_VERSION
#define KAL_VERSION "0.0.0"
#endif

namespace {

struct Options {
  bool Ast = false;
  std::string Emit;
  unsigned OptLevel = 2;
  std::string Output;
  std::string Input;
  std::string Fmf = "none"; // none | safe | all
};

llvm::FastMathFlags fastMathFlags(const std::string &Mode) {
  llvm::FastMathFlags FMF;
  if (Mode == "none")
    return FMF;
  if (Mode != "safe" && Mode != "all")
    throw std::runtime_error("--fmf expects none, safe, or all");
  FMF.setAllowReassoc();
  FMF.setAllowContract();
  FMF.setNoNaNs();
  FMF.setNoInfs();
  FMF.setNoSignedZeros();
  FMF.setAllowReciprocal();
  if (Mode == "all")
    FMF.setApproxFunc();
  return FMF;
}

std::string readAll(std::istream &In) {
  std::ostringstream SS;
  SS << In.rdbuf();
  return SS.str();
}

std::string readInput(const Options &Opts) {
  if (Opts.Input.empty())
    return readAll(std::cin);
  std::ifstream F(Opts.Input);
  if (!F)
    throw std::runtime_error("cannot open " + Opts.Input);
  return readAll(F);
}

int dumpAst(const std::string &Source) {
  kal::PrecedenceTable Precedence = kal::defaultPrecedenceTable();
  kal::Parser P(Source, Precedence);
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
  return 0;
}

// Parses a whole source file into a Program. Function prototypes are
// registered before any body is emitted, so mutual recursion works without
// forward `extern` declarations.
kal::Program parseProgram(const std::string &Source) {
  kal::PrecedenceTable Precedence = kal::defaultPrecedenceTable();
  kal::Parser P(Source, Precedence);
  kal::Program Prog;
  while (!P.atEnd()) {
    P.skipSemicolons();
    if (P.atEnd())
      break;
    switch (P.peekKind()) {
    case kal::TokenKind::Def:
      Prog.addFunction(P.parseFunctionDef());
      break;
    case kal::TokenKind::Extern:
      Prog.addExtern(P.parseExternDecl());
      break;
    default:
      Prog.addTopExpr(P.parseExpression());
      break;
    }
  }
  return Prog;
}

int emitLL(const Options &Opts, const std::string &Source) {
  kal::Program Prog = parseProgram(Source);

  llvm::LLVMContext Ctx;
  kal::CodeGenOptions Options;
  Options.AOT = true;
  Options.FMF = fastMathFlags(Opts.Fmf);
  kal::CodeGen CG(Ctx, Prog.tables(), Options);
  CG.getModule().setTargetTriple(
      llvm::Triple(llvm::sys::getDefaultTargetTriple()));
  if (!Opts.Input.empty())
    CG.enableDebug(Opts.Input, Opts.OptLevel != 0);
  for (const auto &KV : Prog.ProtosOwned)
    CG.emitExtern(*KV.second);
  for (const auto &KV : Prog.DefsOwned)
    CG.emitFunction(*KV.second);
  if (!Prog.TopExprs.empty()) {
    if (Prog.Defs.count("main"))
      throw std::runtime_error(
          "choose a main definition or top-level expressions");
    auto *Entry = CG.beginWrapper("kal_main");
    Entry->setLinkage(llvm::GlobalValue::ExternalLinkage);
    llvm::Value *Value = nullptr;
    for (const auto &E : Prog.TopExprs)
      Value = CG.emitExpr(*E);
    CG.endWrapper(Value);
  }
  CG.finishDebug();

  if (Opts.Emit != "raw") kal::optimizeModule(CG.getModule(), Opts.OptLevel);

  if (Opts.Emit == "obj" || Opts.Emit == "asm") {
    int FD;
    llvm::SmallString<128> Temp;
    if (auto EC =
            llvm::sys::fs::createTemporaryFile("kaleidoscope", "ll", FD, Temp))
      throw std::runtime_error(EC.message());
    llvm::FileRemover Cleanup(Temp);
    llvm::raw_fd_ostream IR(FD, true);
    CG.getModule().print(IR, nullptr);
    IR.close();
    if (IR.has_error())
      throw std::runtime_error("cannot write temporary IR");
    std::string Output = Opts.Output.empty()
                             ? (Opts.Emit == "asm" ? "out.s" : "out.o")
                             : Opts.Output;
    std::string Level = "-O" + std::to_string(Opts.OptLevel);
    return llvm::sys::ExecuteAndWait(
               KAL_LLC, {KAL_LLC, Level,
                         Opts.Emit == "asm" ? "-filetype=asm" : "-filetype=obj",
                         Temp, "-o", Output}) == 0
               ? 0
               : 1;
  }
  if (Opts.Output.empty() || Opts.Output == "-") {
    CG.getModule().print(llvm::outs(), nullptr);
  } else {
    std::error_code EC;
    llvm::raw_fd_ostream OS(Opts.Output, EC);
    if (EC)
      throw std::runtime_error("cannot write " + Opts.Output + ": " +
                               EC.message());
    CG.getModule().print(OS, nullptr);
  }
  return 0;
}

Options parseArgs(int argc, char **argv) {
  Options Opts;
  for (int I = 1; I < argc; ++I) {
    std::string Arg = argv[I];
    if (Arg == "--ast")
      Opts.Ast = true;
    else if (Arg == "--emit-raw-ll")
      Opts.Emit = "raw";
    else if (Arg.rfind("--fmf=", 0) == 0)
      Opts.Fmf = Arg.substr(6);
    else if (Arg == "--emit-ll" || Arg == "--emit-asm" || Arg == "--emit-obj" ||
             Arg == "-emit-ll" || Arg == "-emit-asm" || Arg == "-emit-obj")
      Opts.Emit = Arg.substr(Arg.rfind('-') + 1);
    else if (Arg == "--version") {
      std::printf("kaleidoscope %s\n", KAL_VERSION);
      std::exit(0);
    } else if (Arg.size() == 3 && Arg[0] == '-' && Arg[1] == 'O' &&
               Arg[2] >= '0' && Arg[2] <= '3') {
      Opts.OptLevel = static_cast<unsigned>(Arg[2] - '0');
    } else if (Arg == "-o") {
      if (I + 1 >= argc)
        throw std::runtime_error("-o requires an argument");
      Opts.Output = argv[++I];
    } else if (Arg == "-") {
      Opts.Input.clear();
    } else if (!Arg.empty() && Arg[0] == '-') {
      throw std::runtime_error("unknown flag: " + Arg);
    } else {
      Opts.Input = Arg;
    }
  }
  return Opts;
}

} // namespace

int main(int argc, char **argv) {
  try {
    Options Opts = parseArgs(argc, argv);
    if (Opts.Ast)
      return dumpAst(readInput(Opts));
    if (!Opts.Emit.empty())
      return emitLL(Opts, readInput(Opts));
    if (Opts.Input.empty())
      return kal::runRepl(Opts.OptLevel);

    std::fprintf(stderr,
                 "kaleidoscope %s: AOT compilation not yet implemented\n",
                 KAL_VERSION);
    return 2;
  } catch (const kal::ParseError &E) {
    std::cerr << "parse error: " << E.what() << '\n';
    return 1;
  } catch (const kal::CodegenError &E) {
    std::cerr << "codegen error";
    if (E.getLine() > 0)
      std::cerr << " at line " << E.getLine() << ", col " << E.getCol();
    std::cerr << ": " << E.what() << '\n';
    return 1;
  } catch (const std::runtime_error &E) {
    std::cerr << "error: " << E.what() << '\n';
    return 2;
  }
}

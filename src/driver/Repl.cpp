#include "Repl.h"

#include "../codegen/CodeGen.h"
#include "../codegen/CodegenError.h"
#include "../codegen/Optimizer.h"
#include "../jit/JIT.h"
#include "../parser/Parser.h"
#include "Program.h"

#include <llvm/Config/llvm-config.h>
#include <llvm/ExecutionEngine/Orc/ThreadSafeModule.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/Support/Error.h>

#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <unistd.h>

namespace kal {

namespace {

struct Session {
  std::unique_ptr<KaleidoscopeJIT> JIT;
  Program Prog;
  PrecedenceTable Precedence = defaultPrecedenceTable();
  unsigned OptLevel = 0;
  unsigned AnonCounter = 0;
};

[[noreturn]] void raise(llvm::Error Err) {
  throw std::runtime_error(llvm::toString(std::move(Err)));
}

// Emits one item into a fresh module, optimizes it, and loads it into the
// JIT. Returns the tracker so one-shot modules can be unloaded.
llvm::orc::ResourceTrackerSP
loadItem(Session &S, std::unique_ptr<llvm::LLVMContext> Ctx, CodeGen &CG) {
  optimizeModule(CG.getModule(), S.OptLevel);
  llvm::orc::ThreadSafeModule TSM(CG.takeModule(),
                                  llvm::orc::ThreadSafeContext(std::move(Ctx)));
  auto RT = S.JIT->addModule(std::move(TSM));
  if (!RT)
    raise(RT.takeError());
  return std::move(*RT);
}

void execFunctionDef(Session &S, std::unique_ptr<Function> F) {
  const std::string Name = F->getPrototype().getName();
  if (S.Prog.Defs.count(Name))
    throw CodegenError("redefinition of function '" + Name +
                           "' is not supported in the REPL",
                       F->getPrototype().getLine(), F->getPrototype().getCol());

  // Register before codegen so recursive calls resolve; roll back on error.
  S.Prog.addFunction(std::move(F));
  auto Ctx = std::make_unique<llvm::LLVMContext>();
  CodeGen CG(*Ctx, S.Prog.tables(), CodeGenOptions{});
  try {
    CG.emitFunction(*S.Prog.Defs[Name]);
  } catch (...) {
    S.Prog.Defs.erase(Name);
    S.Prog.DefsOwned.erase(Name);
    S.Prog.Protos.erase(Name);
    S.Prog.ProtosOwned.erase(Name);
    throw;
  }
  loadItem(S, std::move(Ctx), CG);
}

void execTopExpr(Session &S, std::unique_ptr<Expr> E) {
  auto Ctx = std::make_unique<llvm::LLVMContext>();
  CodeGenOptions Opts;
  Opts.AnonId = S.AnonCounter++;
  CodeGen CG(*Ctx, S.Prog.tables(), Opts);
  llvm::Function *Fn = CG.emitTopLevelExpr(*E);
  Fn->setLinkage(llvm::GlobalValue::ExternalLinkage);
  const std::string WrapperName = Fn->getName().str();

  auto RT = loadItem(S, std::move(Ctx), CG);
  auto Addr = S.JIT->lookup(WrapperName);
  if (!Addr)
    raise(Addr.takeError());
  auto *Entry = Addr->toPtr<double (*)()>();
  std::printf("=> %.10g\n", Entry());

  // The wrapper ran once; unload its module so long sessions stay lean.
  if (auto Err = RT->remove())
    llvm::consumeError(std::move(Err));
}

void processBuffer(Session &S, std::string &Buffer) {
  size_t ItemStart = 0;
  try {
    Parser P(Buffer, S.Precedence);
    for (;;) {
      P.skipSemicolons();
      if (P.atEnd())
        break;
      ItemStart = P.offset();
      switch (P.peekKind()) {
      case TokenKind::Def:
        execFunctionDef(S, P.parseFunctionDef());
        break;
      case TokenKind::Extern:
        S.Prog.addExtern(P.parseExternDecl());
        break;
      default:
        execTopExpr(S, P.parseExpression());
        break;
      }
    }
    Buffer.clear();
  } catch (const ParseError &E) {
    if (E.atEof()) {
      // Incomplete item: keep only its unparsed tail and read more input.
      Buffer.erase(0, ItemStart);
      return;
    }
    std::cerr << "parse error: " << E.what() << '\n';
    Buffer.clear();
  } catch (const CodegenError &E) {
    std::cerr << "codegen error: " << E.what() << '\n';
    Buffer.clear();
  } catch (const std::runtime_error &E) {
    std::cerr << "error: " << E.what() << '\n';
    Buffer.clear();
  }
}

} // namespace

int runRepl(unsigned OptLevel) {
  Session S;
  S.OptLevel = OptLevel;

  auto JITOrErr = KaleidoscopeJIT::create();
  if (!JITOrErr) {
    std::cerr << "failed to create JIT: "
              << llvm::toString(JITOrErr.takeError()) << '\n';
    return 1;
  }
  S.JIT = std::move(*JITOrErr);

  const bool TTY = isatty(fileno(stdin)) != 0;
  if (TTY)
    std::printf("kaleidoscope REPL (LLVM %s) — Ctrl-D to exit\n",
                LLVM_VERSION_STRING);

  std::string Buffer;
  std::string Line;
  for (;;) {
    if (TTY) {
      std::fputs(Buffer.empty() ? "> " : ". ", stdout);
      std::fflush(stdout);
    }
    if (!std::getline(std::cin, Line))
      break;
    Buffer += Line;
    Buffer += '\n';
    if (!Buffer.empty())
      processBuffer(S, Buffer);
  }
  return 0;
}

} // namespace kal

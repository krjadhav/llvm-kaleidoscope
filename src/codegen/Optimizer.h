#pragma once

namespace llvm {
class Module;
}

namespace kal {

// Runs mem2reg only: promotes the alloca-based mutable locals that codegen
// emits into clean SSA. Always applied, even at -O0.
void promoteMemoryToRegister(llvm::Module &M);

// Runs the new-pass-manager default pipeline at the given level (0-3).
// Level 0 is equivalent to promoteMemoryToRegister.
void optimizeModule(llvm::Module &M, unsigned OptLevel);

} // namespace kal

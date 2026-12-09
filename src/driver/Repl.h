#pragma once

namespace kal {

// Interactive read-eval-print loop over stdin/stdout. Reads until EOF, so it
// also works as a batch interpreter (`kaleidoscope < program.k`).
int runRepl(unsigned OptLevel);

} // namespace kal

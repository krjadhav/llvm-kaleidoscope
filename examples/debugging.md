Build the sample at -O0 to keep calls visible when stepping. On macOS,
dsymutil collects DWARF from the linked objects into a dSYM bundle.

```sh
build/kaleidoscope -O0 --emit-obj examples/stepping.k -o build/stepping.o
cc src/runtime/Main.c build/stepping.o -o build/stepping
dsymutil build/stepping
lldb build/stepping
```

In LLDB, run `b stepping.k:4`, `run`, then `step` to enter square on line 2.
The C entry point prints the result of a zero-argument Kaleidoscope main
or the last top-level expression.

#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
check() {
  actual=$(printf '%s\n' "$1" | build/kaleidoscope)
  if [[ "$actual" != "$2" ]]; then
    printf 'expected [%s], got [%s]\n' "$2" "$actual" >&2
    exit 1
  fi
}
check $'def f(x) x*x\nf(3)' '=> 9'
check $'extern sin(x);\nsin(0.0)' '=> 0'
check $'def fib(n) if n<2 then n else fib(n-1)+fib(n-2)\nfib(10)' '=> 55'
check $'extern printd(x);\nprintd(7)' $'7\n=> 7'

; ModuleID = 'kaleidoscope'
source_filename = "kaleidoscope"
target triple = "arm64-apple-darwin24.6.0"

; Function Attrs: nofree nosync nounwind memory(none)
define double @fib(double %n) local_unnamed_addr #0 {
entry:
  %cmp = fcmp olt double %n, 2.000000e+00
  br i1 %cmp, label %common.ret8, label %else

common.ret8:                                      ; preds = %entry, %else
  %common.ret8.op = phi double [ %add, %else ], [ %n, %entry ]
  ret double %common.ret8.op

else:                                             ; preds = %entry
  %sub = fadd double %n, -1.000000e+00
  %fib = tail call double @fib(double %sub)
  %sub6 = fadd double %n, -2.000000e+00
  %fib7 = tail call double @fib(double %sub6)
  %add = fadd double %fib, %fib7
  br label %common.ret8
}

attributes #0 = { nofree nosync nounwind memory(none) }

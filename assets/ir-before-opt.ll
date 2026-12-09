; ModuleID = 'kaleidoscope'
source_filename = "kaleidoscope"
target triple = "arm64-apple-darwin24.6.0"

define double @fib(double %n) {
entry:
  %n1 = alloca double, align 8
  store double %n, ptr %n1, align 8
  %n2 = load double, ptr %n1, align 8
  %cmp = fcmp olt double %n2, 2.000000e+00
  %bool = uitofp i1 %cmp to double
  %ifcond = fcmp one double %bool, 0.000000e+00
  br i1 %ifcond, label %then, label %else

then:                                             ; preds = %entry
  %n3 = load double, ptr %n1, align 8
  br label %ifcont

else:                                             ; preds = %entry
  %n4 = load double, ptr %n1, align 8
  %sub = fsub double %n4, 1.000000e+00
  %fib = call double @fib(double %sub)
  %n5 = load double, ptr %n1, align 8
  %sub6 = fsub double %n5, 2.000000e+00
  %fib7 = call double @fib(double %sub6)
  %add = fadd double %fib, %fib7
  br label %ifcont

ifcont:                                           ; preds = %else, %then
  %ifresult = phi double [ %n3, %then ], [ %add, %else ]
  ret double %ifresult
}

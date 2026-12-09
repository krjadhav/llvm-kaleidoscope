extern "C" double __enzyme_autodiff(void *, ...);

static double polynomial(double X) {
  double Value = 1;
  for (int I = 0; I < 10; ++I)
    Value = Value * X + 1;
  return Value;
}

extern "C" double baseline(double X) {
  return __enzyme_autodiff(reinterpret_cast<void *>(polynomial), X);
}

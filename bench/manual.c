double baseline(double x) {
  double result = 10;
  for (int i = 9; i > 0; --i)
    result = result * x + i;
  return result;
}

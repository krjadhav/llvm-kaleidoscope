#include <stdio.h>

extern double kal_main(void);

int main(void) {
  printf("%.17g\n", kal_main());
  return 0;
}

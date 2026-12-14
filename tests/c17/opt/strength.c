/* Strength reduction: unsigned mul/div/rem by powers of two; signed division is kept. */
#include <stdio.h>
unsigned gu = 1234567u;
int gs = -7;
int main(void) {
  unsigned x = gu;
  unsigned a = x * 32u, b = x / 8u, c = x % 16u;
  int s = gs;
  int d = s / 2, e = s * 4;
  printf("%u %u %u %d %d\n", a, b, c, d, e);
  return 0;
}

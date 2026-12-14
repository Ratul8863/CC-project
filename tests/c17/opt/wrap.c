/* Folding must respect wraparound at each width and must never fold UB/traps. */
#include <stdio.h>
#include <limits.h>
int never_called(void) {
  int z = 0;
  return 1 / z; /* must stay a run-time sdiv: folding division by zero is forbidden */
}
int main(void) {
  unsigned u = UINT_MAX;
  unsigned v = u + 1u;              /* 0 */
  unsigned char c = (unsigned char)300; /* 44 */
  signed char sc = (signed char)200;    /* -56 */
  unsigned short us = (unsigned short)-1; /* 65535 */
  long long big = 4000000000LL * 3;     /* 12000000000 */
  unsigned long long ull = 0ULL - 1ULL; /* 18446744073709551615 */
  int q = -7 / 2, r = -7 % 2;           /* -3, -1 */
  unsigned uq = 7u / 2u, ur = 7u % 2u;  /* 3, 1 */
  int sh = 1 << 30;                     /* 1073741824 */
  int ash = -16 >> 2;                   /* -4 (arithmetic on this target) */
  unsigned lsh = 0x80000000u >> 31;     /* 1 */
  int lt = (unsigned)-1 > 1u;           /* 1: unsigned compare */
  int slt = -1 < 1;                     /* 1: signed compare */
  printf("%u %u %d %u %lld %llu\n", v, c, sc, us, big, ull);
  printf("%d %d %u %u %d %d %u %d %d\n", q, r, uq, ur, sh, ash, lsh, lt, slt);
  return 0;
}

/* Optimizer must not break aliasing, address-taken locals, unions, control flow. */
#include <stdio.h>
#include <string.h>

struct P { int x, y; };
union U { int i; unsigned char b[4]; };

static void bump(int *p) { *p += 10; }
static int side = 0;
static int touch(int v) { side++; return v; }

int main(void) {
  int a = 1;
  int *pa = &a;          /* a is address-taken: no forwarding across *pa */
  a = 2;
  *pa = 3;
  int r1 = a;            /* 3 */
  bump(&a);              /* 13 */
  int r2 = a;

  int k = 5;
  k = k * 2;             /* 10 */
  k = k + k;             /* 20 */
  int r3 = k;

  union U u;
  u.i = 0x01020304;
  int r4 = u.b[0] + u.b[3];   /* 4 + 1 = 5 on little-endian */

  struct P p = {7, 9}, q;
  q = p;
  q.x = q.x * 4;          /* 28 */
  int r5 = q.x + p.x;     /* 35 */

  int s = 0;
  for (int i = 0; i < 10; i++) {
    switch (i % 3) {
    case 0: s += i; break;
    case 1: s -= 1; break;
    default: continue;
    }
    if (i == 7) goto done;
  }
done:;
  int r6 = s;             /* i=0:0 1:-1 3:+3 4:-1 6:+6 7:-1 -> 6 */

  int t = (touch(0) && touch(1)) || touch(2);   /* side == 2, t == 1 */
  int z = 0;
  int r7 = z ? 100 / z : 42;                    /* division never executed */
  unsigned w = 0u;
  w = w - 1u;
  w = w / 2u;                                   /* 2147483647 */
  char buf[8];
  strcpy(buf, "abc");
  buf[1] = 'X';

  printf("%d %d %d %d %d %d %d %d %d %u %s\n", r1, r2, r3, r4, r5, r6, t, side, r7, w, buf);
  return 0;
}

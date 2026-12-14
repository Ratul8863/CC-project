/* Local CSE: (a*b) is computed once; repeated loads of a/b are forwarded. */
#include <stdio.h>
int g(int a, int b) { return (a * b) + (a * b) + (a * b); }
int h(int a, int b) { int t = a + b; int s = a + b; return t * s; }
int main(void) {
  printf("%d %d\n", g(6, 7), h(3, 4));
  return 0;
}

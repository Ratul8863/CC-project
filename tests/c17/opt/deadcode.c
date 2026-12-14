/* Constant branches fold to jumps; unreachable blocks and unused temps are removed. */
#include <stdio.h>
int main(void) {
  int debug = 0;
  int unused = 41 * 3 + 7;
  int n = 5;
  if (debug) {
    printf("debug on\n");
  } else {
    printf("debug off\n");
  }
  while (0) {
    printf("never\n");
  }
  for (int i = 0; i < 3; i++) n += i;
  printf("n=%d\n", n);
  return 0;
}

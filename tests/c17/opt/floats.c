/* Float folding uses IEEE semantics; x + 0.0 is not simplified (x may be -0.0). */
#include <stdio.h>
double gneg = -0.0;
int main(void) {
  double d = 0.1 + 0.2;
  float f = 1.0f / 3.0f;
  double y = gneg + 0.0;   /* -0.0 + 0.0 == +0.0 : must not become gneg */
  double m = gneg * 1.0;   /* stays -0.0 */
  int t = (int)3.9;
  int n = (int)-3.9;
  unsigned char uc = (unsigned char)-1;
  double fromu = (double)4294967295u;
  printf("%.17g %.9g %g %g %d %d %u %.1f\n", d, f, y, m, t, n, uc, fromu);
  return 0;
}

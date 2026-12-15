#include <stdio.h>
#include <math.h>
#include <stdlib.h>
int main(void) {
    printf("%.3f %.3f %.3f\n", fmin(2, 3), fmax(-1, -2), cbrt(27));
    printf("%.4f %.4f\n", pow(-2, 3), pow(2, -2));
    printf("%.3f %.3f\n", asin(1.0) * 2, acos(-1.0));
    printf("%.3f %.3f\n", sinh(0), cosh(0));
    printf("%ld %ld\n", labs(-7L), lround(2.5));
    printf("%d %d\n", (int)floor(-0.5), (int)ceil(0.0001));
    printf("%.2f\n", fabs(-0.0));
    double ip;
    double frac = modf(3.75, &ip);
    printf("%.2f %.2f\n", ip, frac);
    printf("%d\n", isnan(sqrt(-1.0)) != 0);
    printf("%d\n", isinf(1.0 / 0.0) != 0);
    int e; double mant = frexp(48.0, &e);
    printf("%.3f %d %.1f %.1f\n", mant, e, ldexp(0.75, 4), exp2(5));
    return 0;
}

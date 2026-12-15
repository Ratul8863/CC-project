#include <stdio.h>
int main(void) {
    double d = 3.14159265358979;
    float f = 2.5f;
    printf("%f %.2f %.0f %10.3f|\n", d, d, d, d);
    printf("%e %.3e %E\n", d * 1000, d, 0.000123);
    printf("%g %g %g %g\n", d, 100000.0, 1e-5, 1234567.0);
    printf("%f %f\n", f, f * 2);
    printf("%.3f\n", 1.0 / 3.0);
    printf("%-8.2f|%8.2f|\n", -1.5, 1.5);
    printf("%.1f %.1f\n", 0.05, 0.25);
    return 0;
}

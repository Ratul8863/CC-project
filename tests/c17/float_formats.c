#include <stdio.h>
int main(void) {
    printf("%g %g %g %g\n", 0.0001, 0.00001, 123456.0, 1234567.0);
    printf("%.10g %.3g %#g\n", 3.14159265358979, 1234.5678, 1.0);
    printf("%f\n", 1e15);
    printf("%.2f %.2f %.2f\n", 2.675, 1.005, -0.004);
    printf("%+.3f %+.3f\n", 1.0, -1.0);
    printf("%08.3f|%-10.1f|\n", -3.14159, 2.0);
    printf("%.0f %.0f %.0f %.0f\n", 0.5, 1.5, 2.5, -0.5);
    float f = 1.1f;
    printf("%.10f\n", f);
    double d = 1.0 / 7;
    printf("%.17f\n", d);
    printf("%5.1f%%\n", 45.678);
    printf("%10.4e|\n", 12345.678);
    return 0;
}

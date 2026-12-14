#include <stdio.h>
#include <math.h>
#include <stdlib.h>
int main(void) {
    double r = sqrt(2.0);
    printf("%.6f %.1f %.3f\n", r, pow(2.0, 10.0), fabs(-3.25));
    printf("%.0f %.0f %d %d\n", floor(2.7), ceil(2.1), abs(-7), atoi("123"));
    double x = 7;
    int i = (int)(x / 2);
    float f = 1.5f;
    double d = f * 2;
    printf("%d %.2f %.2f %d\n", i, x / 2, d, (int)-2.9);
    unsigned u = 3000000000u;
    printf("%u %d\n", u + 1u, (int)(u > 5));
    return 0;
}

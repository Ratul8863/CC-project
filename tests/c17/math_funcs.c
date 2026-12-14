#include <stdio.h>
#include <math.h>
int main(void) {
    printf("%.4f %.4f %.4f\n", sqrt(2.0), pow(2, 10), fabs(-3.25));
    printf("%.1f %.1f %.1f %.1f\n", floor(-2.5), ceil(-2.5), round(2.5), trunc(-2.7));
    printf("%.4f %.4f %.4f\n", sin(M_PI / 6), cos(0), tan(M_PI / 4));
    printf("%.4f %.4f %.4f\n", exp(1), log(M_E), log10(1000));
    printf("%.4f %.4f\n", fmod(10, 3), hypot(3, 4));
    printf("%.4f\n", atan2(1, 1) * 4);
    double r = 2.0;
    printf("area=%.3f\n", M_PI * r * r);
    int n = 49;
    printf("%d\n", (int)sqrt(n));
    printf("%.3f\n", sqrtf(2.0f));
    return 0;
}

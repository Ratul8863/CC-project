#include <stdio.h>
#include <math.h>
int main(void) {
    double z = 0.0;
    double nan = z / z;
    double inf = 1.0 / z;
    printf("%d %d %d\n", nan == nan, nan != nan, nan < 1.0);
    printf("%d %d %d\n", inf > 1e308, -inf < -1e308, inf == inf + 1);
    printf("%d %d\n", isnan(nan) != 0, isinf(-inf) != 0);
    double negz = -0.0;
    printf("%d %.1f\n", negz == 0.0, 1.0 / negz < 0 ? -1.0 : 1.0);
    float ff = 1e30f;
    ff *= 1e10f;
    printf("%d\n", isinf(ff) != 0);
    printf("%d\n", (int)(0.1 + 0.2 == 0.3));
    printf("%d\n", fabs((0.1 + 0.2) - 0.3) < 1e-9);
    return 0;
}

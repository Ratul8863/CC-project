#include <stdio.h>
float c2f(float c) { return c * 9 / 5 + 32; }
int main(void) {
    printf("%6s %8s\n", "C", "F");
    for (int c = -20; c <= 40; c += 20) printf("%6d %8.1f\n", c, c2f(c));
    float total = 0;
    for (int i = 1; i <= 10; i++) total += 0.1f;
    printf("%.6f\n", total);
    double dt = 0;
    for (int i = 0; i < 10; i++) dt += 0.1;
    printf("%.15f %d\n", dt, dt == 1.0);
    return 0;
}

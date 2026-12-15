#include <stdio.h>
#include <math.h>
double newton_sqrt(double x) { double g = x / 2; for (int i = 0; i < 30; i++) g = (g + x / g) / 2; return g; }
double integrate(double (*f)(double), double a, double b, int n) {
    double h = (b - a) / n, s = (f(a) + f(b)) / 2;
    for (int i = 1; i < n; i++) s += f(a + i * h);
    return s * h;
}
double sq(double x) { return x * x; }
int main(void) {
    printf("%.6f %.6f\n", newton_sqrt(2), sqrt(2));
    printf("%.4f\n", integrate(sq, 0, 3, 1000));
    printf("%.4f\n", integrate(sin, 0, M_PI, 1000));
    double pi = 0;
    for (int k = 0; k < 100000; k++) pi += (k % 2 ? -4.0 : 4.0) / (2 * k + 1);
    printf("%.4f\n", pi);
    float fsum = 0;
    for (int i = 0; i < 1000; i++) fsum += 0.001f;
    printf("%.3f\n", fsum);
    double compound = 1000;
    for (int y = 0; y < 10; y++) compound *= 1.05;
    printf("%.2f\n", compound);
    return 0;
}

#include <stdio.h>
int main(void) {
    float f = 0.1f;
    double d = 0.1;
    printf("%d %d\n", f == d, (float)d == f);
    double x = 2.0 / 3;
    int i = (int)(x * 100);
    printf("%d\n", i);
    unsigned u = (unsigned)3.99;
    printf("%u\n", u);
    double neg = -0.0;
    printf("%.1f %d\n", neg, neg == 0.0);
    double big = 1e10;
    long long b = (long long)big;
    printf("%lld\n", b);
    float g = 16777217;
    printf("%.1f\n", g);
    printf("%d %d %d\n", 1.5 > 1, 2.0 <= 2, 3.0f != 3);
    double div = 7;
    div /= 2;
    printf("%.2f\n", div);
    int k = 10;
    k *= 1.5;
    printf("%d\n", k);
    return 0;
}

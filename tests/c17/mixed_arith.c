#include <stdio.h>
int main(void) {
    int a = 7, b = 2;
    double x = a / b;
    double y = (double)a / b;
    double z = a / 2.0;
    int t = 9.99;
    int neg = -9.99;
    float f = 1 / 3.0f;
    printf("%.2f %.2f %.2f %d %d %.4f\n", x, y, z, t, neg, f);
    printf("%d\n", (int)(2.5 * 4));
    printf("%.1f\n", 5 + 0.5);
    long long ll = 1LL << 40;
    printf("%lld\n", ll);
    double big = ll;
    printf("%.0f\n", big);
    printf("%d\n", -7 / 2);
    printf("%d\n", -7 % 2);
    printf("%d\n", 7 % -2);
    char c = 'a';
    printf("%d\n", c + 1);
    printf("%.3f\n", c / 2.0);
    return 0;
}

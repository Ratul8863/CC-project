#include <stdio.h>
int main(void) {
    char c = 'a';
    c += 1.7;
    int i = 5;
    i /= 2.0;
    unsigned u = 10;
    u -= 20;
    short s = 1000;
    s *= 100;
    double d = 7;
    d /= 2;
    printf("%c %d %u %d %.1f\n", c, i, u, s, d);
    char r = 300;
    printf("%d\n", r);
    char q;
    int v = (q = 300);
    printf("%d\n", v);
    int a, b, e;
    a = b = e = 7;
    printf("%d %d %d\n", a, b, e);
    double x; int y;
    x = y = 3.9;
    printf("%.1f %d\n", x, y);
    unsigned char uc = -1;
    printf("%d\n", uc);
    float f = 3.999f;
    int fi = f;
    printf("%d %d\n", fi, (int)-3.999);
    unsigned long long big = 1e19;
    printf("%llu\n", big);
    printf("%d\n", (short)70000);
    printf("%d\n", (unsigned char)(-200));
    return 0;
}

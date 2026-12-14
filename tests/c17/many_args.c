#include <stdio.h>
long long sum10(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j) {
    return a + 2LL * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h + 9 * i + 10 * j;
}
double mixd(int a, double b, char c, float d, long long e, double f, double g, double h, double i, double j, double k, int l) {
    return a + b + c + d + e + f + g + h + i + j + k + l;
}
struct P3 { float x, y, z; };
struct P3 scale3(struct P3 p, float k, int n) { p.x *= k; p.y *= k * n; p.z += n; return p; }
struct Mix { char c; double d; int i; };
struct Mix bump(struct Mix m, int k) { m.c += k; m.d *= k; m.i -= k; return m; }
int main(void) {
    printf("%lld\n", sum10(1, 2, 3, 4, 5, 6, 7, 8, 9, 10));
    printf("%.2f\n", mixd(1, 2.5, 'A', 1.25f, 10000000000LL, 1, 2, 3, 4, 5, 6.5, 7));
    struct P3 p = {1, 2, 3};
    struct P3 q = scale3(p, 1.5f, 2);
    printf("%.2f %.2f %.2f\n", q.x, q.y, q.z);
    struct Mix m = {'a', 2.5, 10};
    m = bump(m, 3);
    printf("%c %.1f %d\n", m.c, m.d, m.i);
    return 0;
}

#include <stdio.h>
#include <limits.h>
int safe_add(int a, int b, int *out) {
    if ((b > 0 && a > INT_MAX - b) || (b < 0 && a < INT_MIN - b)) return 0;
    *out = a + b;
    return 1;
}
int main(void) {
    int r;
    printf("%d\n", safe_add(INT_MAX, 1, &r));
    int okr = safe_add(100, -50, &r);
    printf("%d %d\n", okr, r);
    unsigned a = UINT_MAX, b = 2;
    printf("%u %d\n", a + b, a + b < a);
    long long f = 1;
    int n;
    for (n = 1; n < 30; n++) { if (f > LLONG_MAX / n) break; f *= n; }
    printf("%d %lld\n", n - 1, f);
    int x = INT_MIN;
    printf("%d %u\n", x, (unsigned)x);
    printf("%lld\n", (long long)INT_MAX * 2);
    return 0;
}

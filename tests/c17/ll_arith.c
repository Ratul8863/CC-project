#include <stdio.h>
int main(void) {
    long long a = -9000000000LL, b = 7;
    printf("%lld %lld\n", a / b, a % b);
    unsigned long long u = 18446744073709551615ULL;
    printf("%llu %llu\n", u, u / 10);
    printf("%llx\n", u >> 4);
    long long m = 1;
    for (int i = 0; i < 62; i++) m *= 2;
    printf("%lld\n", m);
    unsigned long long h = 1469598103934665603ULL;
    const char *s = "hash me";
    while (*s) { h ^= (unsigned char)*s++; h *= 1099511628211ULL; }
    printf("%llu\n", h);
    long long neg = -5;
    printf("%llu\n", (unsigned long long)neg);
    printf("%lld\n", (long long)3.99e15);
    printf("%d\n", (int)(a >> 63));
    return 0;
}

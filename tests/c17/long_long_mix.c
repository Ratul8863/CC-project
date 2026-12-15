#include <stdio.h>
int main(void) {
    long long a = -7, b = 2;
    printf("%lld %lld %lld %lld\n", a / b, a % b, -a / b, a % -b);
    unsigned char uc = 250;
    int x = uc * 1000;
    printf("%d\n", x);
    unsigned u = 5;
    long long mixed = u - 10;
    printf("%lld\n", mixed);
    long long mixed2 = (long long)u - 10;
    printf("%lld\n", mixed2);
    int i = -3;
    unsigned long long ull = i;
    printf("%llu\n", ull);
    long long shifted = (long long)1 << 40 | 5;
    printf("%lld %lld\n", shifted, shifted >> 38);
    printf("%lld\n", 3000000000LL * 3);
    int prod = 46341 * 46340;
    printf("%d\n", prod);
    return 0;
}

#include <stdio.h>
int main(void) {
    long l = 123456L;
    unsigned long ul = 4000000000UL;
    long long ll = -9000000000000LL;
    printf("%ld %lu %lld\n", l, ul, ll);
    short s = -300;
    unsigned short us = 60000;
    printf("%d %d\n", s, us);
    long long prod = 100000LL * 100000;
    printf("%lld\n", prod);
    int ov = 2147483647;
    long long widened = (long long)ov + 1;
    printf("%lld\n", widened);
    printf("%lld\n", (long long)l * l);
    return 0;
}

#include <stdio.h>
int main(void) {
    int n = -16;
    printf("%d %d\n", n >> 2, n << 1);
    unsigned u = 0x80000000u;
    printf("%u %u\n", u >> 31, u >> 4);
    unsigned v = 1u << 31;
    printf("%u\n", v);
    long long l = 1LL << 62;
    printf("%lld\n", l >> 60);
    unsigned long long ul = ~0ULL;
    printf("%llu\n", ul >> 60);
    int bits = 0;
    for (unsigned x = 0xF0F0u; x; x >>= 1) bits += x & 1;
    printf("%d\n", bits);
    printf("%d\n", (-1) >> 31);
    char c = (char)0x80;
    printf("%d %d\n", c, (unsigned char)c);
    return 0;
}

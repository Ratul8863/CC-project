#include <stdio.h>
int popcount(unsigned x) { int c = 0; while (x) { x &= x - 1; c++; } return c; }
int is_pow2(unsigned x) { return x && !(x & (x - 1)); }
unsigned reverse_bits(unsigned x) { unsigned r = 0; for (int i = 0; i < 32; i++) { r = (r << 1) | (x & 1); x >>= 1; } return r; }
int main(void) {
    printf("%d %d %d\n", popcount(255), popcount(0xF0F0F0F0u), popcount(0));
    printf("%d %d %d\n", is_pow2(64), is_pow2(65), is_pow2(0));
    printf("%08x\n", reverse_bits(1));
    unsigned flags = 0;
    flags |= 1u << 3; flags |= 1u << 5; flags &= ~(1u << 3); flags ^= 1u << 0;
    printf("%u\n", flags);
    int x = 6, y = 9;
    x ^= y; y ^= x; x ^= y;
    printf("%d %d\n", x, y);
    printf("%d\n", -8 & 0xff);
    printf("%x\n", 0xABCD >> 8 & 0xF);
    printf("%d\n", (5 >> 1) | (5 << 1));
    unsigned char byte = 0xA5;
    printf("%02X %02X\n", (byte & 0xF0) >> 4, byte & 0x0F);
    return 0;
}

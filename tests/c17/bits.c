#include <stdio.h>
int popcount(unsigned v) { int c = 0; while (v) { c += v & 1u; v >>= 1; } return c; }
int main(void) {
    int a = 0x5A, b = 0x0F;
    printf("%d %d %d %d\n", a & b, a | b, a ^ b, ~a);
    printf("%d %d %d\n", 1 << 10, -16 >> 2, (int)(0x80000000u >> 31));
    int x = 10;
    x += 5; x -= 3; x *= 4; x /= 6; x %= 5; x <<= 3; x >>= 1; x |= 1; x &= 7; x ^= 2;
    printf("%d %d\n", x, popcount(0xFFu));
    unsigned char uc = 250;
    uc += 10;
    signed char sc = 127;
    sc++;
    printf("%d %d\n", uc, sc);
    return 0;
}

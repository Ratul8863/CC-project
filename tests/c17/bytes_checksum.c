#include <stdio.h>
#include <string.h>
#include <stdint.h>
uint32_t crc32(const unsigned char *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}
uint16_t fletcher16(const uint8_t *d, int n) {
    uint16_t s1 = 0, s2 = 0;
    for (int i = 0; i < n; i++) { s1 = (s1 + d[i]) % 255; s2 = (s2 + s1) % 255; }
    return (uint16_t)(s2 << 8 | s1);
}
int main(void) {
    const char *msg = "The quick brown fox jumps over the lazy dog";
    printf("%08x\n", crc32((const unsigned char *)msg, strlen(msg)));
    printf("%04x\n", fletcher16((const uint8_t *)"abcde", 5));
    uint8_t x = 200; uint8_t y = 100;
    uint8_t z = x + y;
    printf("%u %d\n", z, x + y);
    int8_t m = 127; m++;
    printf("%d\n", m);
    uint64_t big = UINT64_MAX;
    printf("%llu\n", (unsigned long long)(big / 3));
    return 0;
}

#include <stdio.h>
int main(void) {
    unsigned char a = 200, b = 100;
    int s = a + b;
    unsigned char t = a + b;
    printf("%d %d\n", s, t);
    printf("%d\n", -1 < 0u);
    printf("%d\n", (unsigned char)-1 > 0);
    unsigned short us = 65535;
    printf("%d\n", us * us > 0);
    printf("%u\n", (unsigned)(us * 2));
    int i = -1;
    unsigned u = 1;
    printf("%d\n", i > u);
    long long ll = -1;
    printf("%d\n", ll < 1u);
    char c = 200;
    printf("%d %d\n", c, c < 0);
    signed char sc = -128;
    sc--;
    printf("%d\n", sc);
    printf("%d\n", ~(unsigned char)0);
    unsigned char m = 0x0f;
    printf("%d\n", (unsigned char)~m);
    short sh = 32767;
    sh++;
    printf("%d\n", sh);
    printf("%u\n", 0u - 1 > 5 ? 1u : 0u);
    printf("%d\n", (int)(3000000000u));
    printf("%lld\n", (long long)(int)4294967295u);
    printf("%d\n", (char)('a' + 200));
    return 0;
}

#include <stdio.h>
int main(void) {
    short s = -12345;
    unsigned short us = 54321;
    signed char sc = -100;
    unsigned char uc = 200;
    long l = -123456;
    unsigned long ul = 123456;
    printf("%hd %hu %hhd %hhu\n", s, us, sc, uc);
    printf("%ld %lu\n", l, ul);
    printf("%hx %hho\n", (unsigned short)0xBEEF, (unsigned char)8);
    float f = 2.5f;
    printf("%f %e %g\n", f, f, f);
    char c = 'z';
    printf("%c %d %x\n", c, c, c);
    _Bool b = 1;
    printf("%d\n", b);
    return 0;
}

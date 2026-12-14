#include <stdio.h>
#include <limits.h>
int main(void) {
    unsigned int u = UINT_MAX;
    u++;
    printf("%u\n", u);
    unsigned int v = 0;
    v--;
    printf("%u\n", v);
    unsigned char b = 255;
    b++;
    printf("%d\n", b);
    unsigned short s = 65535;
    s += 2;
    printf("%d\n", s);
    int neg = -1;
    unsigned int cmp = 1;
    printf("%d\n", neg < (int)cmp);
    printf("%u\n", (unsigned)neg);
    printf("%d %d\n", INT_MAX, INT_MIN);
    printf("%u\n", 7u / 2u);
    printf("%u\n", 4000000000u % 7u);
    return 0;
}

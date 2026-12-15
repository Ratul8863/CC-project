#include <stdio.h>
int main(void) {
    int a = 42, n = -17;
    unsigned u = 3000000000u;
    long long big = 9000000000LL;
    printf("%d %i %u\n", a, n, u);
    printf("[%5d] [%-5d] [%05d] [%+d] [% d]\n", a, a, a, a, a);
    printf("%x %X %o %#x %#o\n", 255, 255, 8, 255, 8);
    printf("%lld %llu\n", big, (unsigned long long)big * 2);
    printf("%c%c%c\n", 'a', 66, '0' + 7);
    printf("100%%\n");
    printf("%hd %hhd\n", (short)70000, (char)300);
    printf("[%*d] [%-*d]\n", 6, 12, 6, 12);
    return 0;
}

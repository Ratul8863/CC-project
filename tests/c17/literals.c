#include <stdio.h>
int main() {
    printf("%d %d %d %d\n", 010, 0XFF, 0x1f, 0b101 == 5);
    printf("%u %ld %lld %llu\n", 10u, 10L, 10LL, 10ULL);
    printf("%.3f %.3f %.3f %.3f\n", .5, 5., 1e-3, 2.5e+2);
    printf("%.2f\n", 1.5f + 1.25F);
    printf("%lld\n", -2147483648LL);
    printf("%d\n", 0x80000000 > 0);
    printf("%u\n", -1u);
    printf("%d\n", -1 < (int)sizeof(int));
    printf("%d\n", -1 < sizeof(int));
    printf("%d %d\n", (int)sizeof(2147483648) == 8, (int)sizeof(0x7fffffff));
    printf("%d\n", 'A' == 65);
    printf("%d\n", (int)1e3);
    return 0;
}

#include <stdio.h>
#include <limits.h>
#if UINT_MAX > INT_MAX && ~0u == 18446744073709551615u && -1 < 0 && (0u - 1) > 0 && (-8 >> 1) == -4 && (0xFFFFFFFFFFFFFFFF >> 63) == 1
#define OK1 1
#endif
#if (1 ? -1 : 0u) > 0 && -7 / 2 == -3 && -7 % 2 == -1 && 18446744073709551615u / 2 == 9223372036854775807
#define OK2 1
#endif
int main(void) {
#line 500
    int l = __LINE__;
    printf("%d %d %d\n", OK1, OK2, l);
    return 0;
}

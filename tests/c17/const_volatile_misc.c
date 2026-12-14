#include <stdio.h>
int main(void) {
    const double PI2 = 6.283;
    volatile int v = 3;
    v++;
    register int r = 4;
    auto int a = 1;
    printf("%.3f %d %d %d\n", PI2, v, r, a);
    const char *const msg = "const ptr";
    printf("%s\n", msg);
    return 0;
}

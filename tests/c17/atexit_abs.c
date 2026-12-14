#include <stdio.h>
#include <stdlib.h>
void bye(void) { printf("atexit handler\n"); }
int main(void) {
    atexit(bye);
    printf("%d %lld\n", abs(-2147483647), llabs(-5000000000LL));
    printf("main done\n");
    return 3;
}

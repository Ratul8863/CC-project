#include <stdio.h>
int main(void) {
    int x, total = 0, n = 0;
    while (scanf("%d", &x) == 1) { total += x; n++; }
    printf("read %d numbers, total %d\n", n, total);
    return 0;
}

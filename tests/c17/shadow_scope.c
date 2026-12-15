#include <stdio.h>
int x = 1;
static int helper(int x) { return x * 10; }
int main(void) {
    printf("%d\n", x);
    int x = 2;
    {
        int x = 3;
        printf("%d\n", x);
        { x++; int x = 100; printf("%d\n", x); }
        printf("%d\n", x);
    }
    printf("%d %d\n", x, helper(x));
    for (int x = 0; x < 2; x++) printf("loop %d\n", x);
    printf("%d\n", x);
    return 0;
}

#include <stdio.h>

int main(void) {
    int a, b;
    if (scanf("%d %d", &a, &b) != 2) {
        fprintf(stderr, "expected two integers on stdin\n");
        return 1;
    }
    printf("Sum = %d\n", a + b);
    return 0;
}

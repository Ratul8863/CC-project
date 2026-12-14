#include <stdio.h>
int main(void) {
    int n = 4;
    for (int i = 1; i <= n; i++) {
        for (int s = 0; s < n - i; s++) printf(" ");
        for (int j = 0; j < 2 * i - 1; j++) printf("*");
        printf("\n");
    }
    for (int i = 1; i <= 4; i++) {
        for (int j = 1; j <= i; j++) printf("%d ", j);
        printf("\n");
    }
    for (int i = 1; i <= 3; i++) {
        for (int j = 1; j <= 3; j++) printf("%3d", i * j);
        printf("\n");
    }
    return 0;
}

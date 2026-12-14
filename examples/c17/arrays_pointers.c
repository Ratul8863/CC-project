#include <stdio.h>

static int sum(const int *p, int n) {
    int total = 0;
    for (int i = 0; i < n; i++) {
        total += *(p + i);
    }
    return total;
}

static void reverse(int *a, int n) {
    for (int i = 0, j = n - 1; i < j; i++, j--) {
        int t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}

int main(void) {
    int values[5] = {3, 1, 4, 1, 5};
    int grid[2][3] = {{1, 2, 3}, {4, 5, 6}};
    reverse(values, 5);
    for (int i = 0; i < 5; i++) {
        printf("%d ", values[i]);
    }
    printf("\nsum = %d, grid[1][2] = %d\n", sum(values, 5), grid[1][2]);
    return 0;
}

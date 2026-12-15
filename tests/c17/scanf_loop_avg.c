#include <stdio.h>
int main(void) {
    int n, x, sum = 0, count = 0;
    scanf("%d", &n);
    for (int i = 0; i < n; i++) {
        scanf("%d", &x);
        sum += x;
        count++;
    }
    printf("sum=%d avg=%.2f\n", sum, count ? (double)sum / count : 0.0);
    return 0;
}

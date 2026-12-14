#include <stdio.h>
int main(void) {
    int a[10] = {5, 3, 9, 1, 7, 2, 8, 6, 4, 0};
    int sum = 0, max = a[0], min = a[0], maxi = 0;
    for (int i = 0; i < 10; i++) {
        sum += a[i];
        if (a[i] > max) { max = a[i]; maxi = i; }
        if (a[i] < min) min = a[i];
    }
    printf("sum=%d max=%d at %d min=%d\n", sum, max, maxi, min);
    int n = sizeof(a) / sizeof(a[0]);
    printf("n=%d\n", n);
    int target = 7, found = -1;
    for (int i = 0; i < n; i++) if (a[i] == target) { found = i; break; }
    printf("found 7 at %d\n", found);
    int rev[10];
    for (int i = 0; i < n; i++) rev[i] = a[n - 1 - i];
    for (int i = 0; i < n; i++) printf("%d%c", rev[i], i == n - 1 ? '\n' : ' ');
    int partial[5] = {1, 2};
    printf("%d %d %d\n", partial[0], partial[1], partial[4]);
    return 0;
}

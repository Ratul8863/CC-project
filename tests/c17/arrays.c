#include <stdio.h>
int sum(int *a, int n) { int s = 0; for (int i = 0; i < n; i++) s += a[i]; return s; }
int main(void) {
    int a[5] = {5, 4, 3, 2, 1};
    int m[3][4];
    int b[] = {1, 2, 3, [6] = 7};
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++)
            m[i][j] = i * 10 + j;
    printf("%d %d %d\n", sum(a, 5), m[2][3], m[1][0] + m[0][1]);
    printf("%d %d %d\n", (int)(sizeof(b) / sizeof(b[0])), b[6], b[4]);
    int *p = a + 1;
    printf("%d %d %d %d\n", *p, p[2], *(a + 4), (int)(&a[4] - p));
    int t[2][2] = {{1, 2}, {3, 4}};
    int u[2][2] = {9, 8, 7};
    printf("%d %d %d %d\n", t[1][0], u[0][1], u[1][0], u[1][1]);
    /* bubble sort */
    for (i = 0; i < 5; i++)
        for (j = 0; j + 1 < 5 - i; j++)
            if (a[j] > a[j + 1]) { int tmp = a[j]; a[j] = a[j + 1]; a[j + 1] = tmp; }
    for (i = 0; i < 5; i++) printf("%d%c", a[i], i == 4 ? '\n' : ' ');
    return 0;
}

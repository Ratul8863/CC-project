#include <stdio.h>
#define N 3
void mul(int a[N][N], int b[N][N], int c[N][N]) {
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            c[i][j] = 0;
            for (int k = 0; k < N; k++) c[i][j] += a[i][k] * b[k][j];
        }
}
int main(void) {
    int a[N][N] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    int b[N][N] = {{9, 8, 7}, {6, 5, 4}, {3, 2, 1}};
    int c[N][N], t[N][N];
    mul(a, b, c);
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) printf("%4d", c[i][j]);
        printf("\n");
    }
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) t[j][i] = a[i][j];
    for (int i = 0; i < N; i++) printf("%d %d %d\n", t[i][0], t[i][1], t[i][2]);
    int trace = 0;
    for (int i = 0; i < N; i++) trace += a[i][i];
    printf("trace=%d size=%d row=%d\n", trace, (int)sizeof a, (int)sizeof a[0]);
    return 0;
}

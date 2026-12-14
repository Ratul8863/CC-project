#include <stdio.h>
int main(void) {
    int r, c;
    scanf("%d %d", &r, &c);
    int m[10][10];
    for (int i = 0; i < r; i++) for (int j = 0; j < c; j++) scanf("%d", &m[i][j]);
    for (int j = 0; j < c; j++) {
        for (int i = 0; i < r; i++) printf("%d%c", m[i][j], i == r - 1 ? '\n' : ' ');
    }
    int rowmax[10];
    for (int i = 0; i < r; i++) { rowmax[i] = m[i][0]; for (int j = 1; j < c; j++) if (m[i][j] > rowmax[i]) rowmax[i] = m[i][j]; }
    for (int i = 0; i < r; i++) printf("row %d max %d\n", i, rowmax[i]);
    return 0;
}

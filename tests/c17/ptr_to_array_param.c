#include <stdio.h>
int sum_rows(int (*m)[3], int rows) {
    int s = 0;
    for (int i = 0; i < rows; i++) for (int j = 0; j < 3; j++) s += m[i][j];
    return s;
}
void fill(char grid[][5], int rows) {
    for (int i = 0; i < rows; i++) { for (int j = 0; j < 4; j++) grid[i][j] = 'a' + i + j; grid[i][4] = 0; }
}
int psize(int a[10]) { return (int)sizeof(a) == (int)sizeof(int *); }
int main(void) {
    int m[4][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {10, 11, 12}};
    printf("%d %d\n", sum_rows(m, 4), sum_rows(m + 2, 2));
    char g[3][5];
    fill(g, 3);
    for (int i = 0; i < 3; i++) printf("%s ", g[i]);
    printf("\n%d\n", psize(m[0]));
    int *flat = &m[0][0];
    printf("%d %d\n", flat[7], (int)(&m[3][2] - &m[0][0]));
    int (*row)[3] = m;
    row++;
    printf("%d %d\n", (*row)[0], **row);
    return 0;
}

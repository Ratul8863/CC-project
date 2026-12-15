#include <stdio.h>
typedef struct { char sym; int cost; } Cell;
#define R 3
#define C 4
int min_path(Cell g[R][C]) {
    int dp[R][C];
    for (int i = 0; i < R; i++)
        for (int j = 0; j < C; j++) {
            int best = 0;
            if (i && j) best = dp[i - 1][j] < dp[i][j - 1] ? dp[i - 1][j] : dp[i][j - 1];
            else if (i) best = dp[i - 1][j];
            else if (j) best = dp[i][j - 1];
            dp[i][j] = best + g[i][j].cost;
        }
    return dp[R - 1][C - 1];
}
int main(void) {
    Cell g[R][C];
    int costs[R][C] = {{1, 3, 1, 2}, {1, 5, 1, 9}, {4, 2, 1, 1}};
    for (int i = 0; i < R; i++) for (int j = 0; j < C; j++) { g[i][j].cost = costs[i][j]; g[i][j].sym = costs[i][j] > 3 ? '#' : '.'; }
    for (int i = 0; i < R; i++) { for (int j = 0; j < C; j++) putchar(g[i][j].sym); putchar('\n'); }
    printf("min path %d\n", min_path(g));
    Cell *flat = &g[0][0];
    int total = 0;
    for (int k = 0; k < R * C; k++) total += flat[k].cost;
    printf("total %d\n", total);
    return 0;
}

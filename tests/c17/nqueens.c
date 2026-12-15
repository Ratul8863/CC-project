#include <stdio.h>
#include <stdbool.h>
#define N 8
int cols[N];
int solutions = 0;
bool safe(int r, int c) {
    for (int i = 0; i < r; i++) {
        int d = cols[i] - c;
        if (d == 0 || d == r - i || d == i - r) return false;
    }
    return true;
}
void solve(int r) {
    if (r == N) {
        if (++solutions == 1) { for (int i = 0; i < N; i++) printf("%d", cols[i]); printf("\n"); }
        return;
    }
    for (int c = 0; c < N; c++) if (safe(r, c)) { cols[r] = c; solve(r + 1); }
}
int main(void) { solve(0); printf("%d\n", solutions); return 0; }

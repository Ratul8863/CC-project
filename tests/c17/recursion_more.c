#include <stdio.h>
#include <string.h>
void rev(char *s, int i, int j) { if (i >= j) return; char t = s[i]; s[i] = s[j]; s[j] = t; rev(s, i + 1, j - 1); }
int bs(const int *a, int lo, int hi, int k) { if (lo > hi) return -1; int m = (lo + hi) / 2; return a[m] == k ? m : a[m] < k ? bs(a, m + 1, hi, k) : bs(a, lo, m - 1, k); }
int sum(const int *a, int n) { return n == 0 ? 0 : *a + sum(a + 1, n - 1); }
long long binom(int n, int k) { static long long memo[40][40]; if (k == 0 || k == n) return 1; if (memo[n][k]) return memo[n][k]; return memo[n][k] = binom(n - 1, k - 1) + binom(n - 1, k); }
void subsets(const char *items, int n) {
    for (int mask = 0; mask < (1 << n); mask++) {
        printf("{");
        for (int i = 0; i < n; i++) if (mask & (1 << i)) printf("%c", items[i]);
        printf("}");
    }
    printf("\n");
}
int count_paths(int r, int c) { if (r == 0 || c == 0) return 1; return count_paths(r - 1, c) + count_paths(r, c - 1); }
int main(void) {
    char s[] = "recursion";
    rev(s, 0, (int)strlen(s) - 1);
    printf("%s\n", s);
    int a[] = {1, 3, 5, 7, 9, 11};
    printf("%d %d %d\n", bs(a, 0, 5, 9), bs(a, 0, 5, 4), sum(a, 6));
    printf("%lld %lld\n", binom(10, 3), binom(36, 18));
    subsets("abc", 3);
    printf("%d\n", count_paths(5, 5));
    return 0;
}

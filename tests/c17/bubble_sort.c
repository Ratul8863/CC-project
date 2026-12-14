#include <stdio.h>
void sort(int a[], int n) {
    for (int i = 0; i < n - 1; i++)
        for (int j = 0; j < n - 1 - i; j++)
            if (a[j] > a[j + 1]) { int t = a[j]; a[j] = a[j + 1]; a[j + 1] = t; }
}
int bsearch_i(const int *a, int n, int key) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] == key) return mid;
        if (a[mid] < key) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}
int main(void) {
    int a[] = {64, 34, 25, 12, 22, 11, 90, -5};
    int n = sizeof a / sizeof *a;
    sort(a, n);
    for (int i = 0; i < n; i++) printf("%d ", a[i]);
    printf("\n%d %d\n", bsearch_i(a, n, 25), bsearch_i(a, n, 13));
    return 0;
}

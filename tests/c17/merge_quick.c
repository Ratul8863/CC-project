#include <stdio.h>
#include <stdlib.h>
void merge(int *a, int lo, int mid, int hi, int *tmp) {
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) tmp[k++] = a[i] <= a[j] ? a[i++] : a[j++];
    while (i < mid) tmp[k++] = a[i++];
    while (j < hi) tmp[k++] = a[j++];
    for (k = lo; k < hi; k++) a[k] = tmp[k];
}
void msort(int *a, int lo, int hi, int *tmp) {
    if (hi - lo < 2) return;
    int mid = (lo + hi) / 2;
    msort(a, lo, mid, tmp); msort(a, mid, hi, tmp);
    merge(a, lo, mid, hi, tmp);
}
void qs(int *a, int lo, int hi) {
    if (lo >= hi) return;
    int p = a[(lo + hi) / 2], i = lo, j = hi;
    while (i <= j) {
        while (a[i] < p) i++;
        while (a[j] > p) j--;
        if (i <= j) { int t = a[i]; a[i] = a[j]; a[j] = t; i++; j--; }
    }
    qs(a, lo, j); qs(a, i, hi);
}
int main(void) {
    enum { N = 2000 };
    int *a = malloc(N * sizeof *a), *b = malloc(N * sizeof *b), *tmp = malloc(N * sizeof *tmp);
    unsigned x = 12345;
    for (int i = 0; i < N; i++) { x = x * 1103515245u + 12345u; a[i] = b[i] = (int)(x >> 16) % 1000 - 500; }
    msort(a, 0, N, tmp);
    qs(b, 0, N - 1);
    int ok = 1;
    for (int i = 0; i < N; i++) { if (a[i] != b[i]) ok = 0; if (i && a[i - 1] > a[i]) ok = 0; }
    printf("ok=%d min=%d max=%d median=%d\n", ok, a[0], a[N - 1], a[N / 2]);
    free(a); free(b); free(tmp);
    return 0;
}

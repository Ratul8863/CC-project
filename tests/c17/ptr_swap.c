#include <stdio.h>
void swap(int *a, int *b) { int t = *a; *a = *b; *b = t; }
void minmax(const int *arr, int n, int *mn, int *mx) {
    *mn = *mx = arr[0];
    for (int i = 1; i < n; i++) {
        if (arr[i] < *mn) *mn = arr[i];
        if (arr[i] > *mx) *mx = arr[i];
    }
}
int main(void) {
    int x = 1, y = 2;
    swap(&x, &y);
    printf("%d %d\n", x, y);
    int arr[] = {4, -2, 9, 0};
    int lo, hi;
    minmax(arr, 4, &lo, &hi);
    printf("%d %d\n", lo, hi);
    int *p = &x;
    *p += 10;
    printf("%d\n", x);
    int **pp = &p;
    **pp = 99;
    printf("%d %d\n", x, *p == **pp);
    return 0;
}

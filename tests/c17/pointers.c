#include <stdio.h>
void swap(int *x, int *y) { int t = *x; *x = *y; *y = t; }
void fill(int *p, int n, int v) { while (n-- > 0) *p++ = v; }
int main(void) {
    int a = 1, b = 2;
    swap(&a, &b);
    int arr[4];
    fill(arr, 4, 7);
    int *q = &arr[1];
    *q = 9;
    int **pp = &q;
    **pp += 1;
    char s[] = "xyz";
    char *c = s;
    c++;
    printf("%d %d %d %d %c %d\n", a, b, arr[1], arr[3], *c, q == &arr[1]);
    int *np = NULL;
    printf("%d %d\n", np == 0, !np);
    long diff = &arr[3] - &arr[0];
    printf("%ld\n", diff);
    return 0;
}

#include <stdio.h>
#include <stdlib.h>
int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
int add(int a, int b) { return a + b; }
int mul(int a, int b) { return a * b; }
int apply(int (*f)(int, int), int x, int y) { return f(x, y); }
int main(void) {
    int v[6] = {5, 2, 9, 1, 7, 3};
    qsort(v, 6, sizeof(int), cmp_int);
    for (int i = 0; i < 6; i++) printf("%d ", v[i]);
    int (*ops[2])(int, int) = {add, mul};
    printf("| %d %d %d\n", apply(add, 3, 4), ops[1](5, 6), (*ops[0])(1, 1));
    return 0;
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int add(int a, int b) { return a + b; }
int sub(int a, int b) { return a - b; }
int mul(int a, int b) { return a * b; }
int apply(int (*f)(int, int), int a, int b) { return f(a, b); }
void each(int *a, int n, void (*fn)(int *)) { for (int i = 0; i < n; i++) fn(&a[i]); }
void dbl(int *x) { *x *= 2; }
int desc(const void *a, const void *b) { return *(const int *)b - *(const int *)a; }
int bylen(const void *a, const void *b) { return (int)strlen(*(char *const *)a) - (int)strlen(*(char *const *)b); }
typedef int (*binop)(int, int);
int main(void) {
    binop ops[] = {add, sub, mul};
    const char *names[] = {"add", "sub", "mul"};
    for (int i = 0; i < 3; i++) printf("%s=%d ", names[i], apply(ops[i], 7, 3));
    printf("\n");
    int (*fp)(int, int) = &mul;
    printf("%d %d\n", fp(4, 5), (*fp)(2, 3));
    int a[] = {3, 1, 4, 1, 5};
    each(a, 5, dbl);
    qsort(a, 5, sizeof(int), desc);
    for (int i = 0; i < 5; i++) printf("%d ", a[i]);
    printf("\n");
    char *w[] = {"banana", "fig", "apple", "kiwi"};
    qsort(w, 4, sizeof(char *), bylen);
    printf("%s %s\n", w[0], w[3]);
    printf("%d\n", fp == mul);
    return 0;
}

#include <stdio.h>
int add1(int x) { return x + 1; }
int mul2(int x) { return x * 2; }
int (*fns[2])(int) = {add1, mul2};
int (*get(int i))(int) { return fns[i]; }
int apply_all(int (**list)(int), int n, int v) { for (int i = 0; i < n; i++) v = list[i](v); return v; }
typedef int (*Op)(int);
Op ops_table[] = {mul2, add1, mul2};
int main(void) {
    printf("%d\n", get(1)(get(0)(4)));
    printf("%d\n", apply_all(fns, 2, 10));
    printf("%d\n", apply_all(ops_table, 3, 1));
    int (*(*pp))(int) = &fns[0];
    printf("%d\n", (*pp)(41));
    int m[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int (*pm)[3] = m;
    int *arrp[2] = {m[0], m[1]};
    printf("%d %d\n", pm[1][2], arrp[0][1]);
    char *(*strs)[2];
    char *pair[2] = {"left", "right"};
    strs = &pair;
    printf("%s\n", (*strs)[1]);
    return 0;
}

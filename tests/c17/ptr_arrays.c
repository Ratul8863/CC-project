#include <stdio.h>
int main(void) {
    const char *names[] = {"alpha", "beta", "gamma", "delta"};
    int n = sizeof names / sizeof names[0];
    for (int i = 0; i < n; i++) printf("%d:%s ", i, names[i]);
    printf("\n");
    const char **pp = names;
    printf("%s %c\n", *(pp + 2), **(pp + 3));
    int x = 1, y = 2, z = 3;
    int *ptrs[3] = {&x, &y, &z};
    for (int i = 0; i < 3; i++) *ptrs[i] *= 10;
    printf("%d %d %d\n", x, y, z);
    const int c = 5;
    const int *cp = &c;
    int v = 7;
    int *const fixed = &v;
    *fixed = 8;
    printf("%d %d\n", *cp, v);
    return 0;
}

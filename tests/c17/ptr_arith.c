#include <stdio.h>
int main(void) {
    int a[] = {10, 20, 30, 40, 50};
    int *p = a;
    printf("%d %d %d\n", *p, *(p + 2), p[4]);
    p++;
    printf("%d\n", *p);
    p += 2;
    printf("%d %d\n", *p, *(p - 1));
    int *end = a + 5;
    printf("%d\n", (int)(end - a));
    int sum = 0;
    for (int *q = a; q < end; q++) sum += *q;
    printf("%d\n", sum);
    printf("%d\n", p > a);
    char s[] = "abcdef";
    char *c = s + 3;
    printf("%c %s\n", *c, c);
    printf("%d\n", 2[a]);
    int *np = NULL;
    printf("%d\n", np == 0);
    double d[3] = {1.5, 2.5, 3.5};
    double *dp = d;
    printf("%.1f\n", *(dp + 2));
    return 0;
}

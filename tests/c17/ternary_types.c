#include <stdio.h>
int main(void) {
    int i = 3;
    double d = i > 2 ? 1 : 2.5;
    printf("%.1f\n", d);
    printf("%.1f\n", i > 5 ? 1 : 2.5);
    unsigned u = 1;
    printf("%d\n", (i > 0 ? -1 : u) > 0);
    int a[2] = {5, 6}, b[2] = {7, 8};
    int *p = i ? a : b;
    printf("%d\n", p[1]);
    char *s = NULL;
    const char *msg = s ? s : "default";
    printf("%s\n", msg);
    void *vp = i ? (void *)a : NULL;
    printf("%d\n", *(int *)vp);
    int m = i > 2 ? i < 5 ? 1 : 2 : 3;
    printf("%d\n", m);
    long long ll = i ? 1 : 10000000000LL;
    printf("%lld\n", ll);
    return 0;
}

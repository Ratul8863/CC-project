#include <stdio.h>
int calls = 0;
int f(int v) { calls++; printf("f(%d) ", v); return v; }
int main(void) {
    int r = f(0) && f(1);
    printf("-> %d\n", r);
    r = f(1) || f(2);
    printf("-> %d\n", r);
    r = f(0) ? f(10) : f(20);
    printf("-> %d\n", r);
    r = (f(1), f(2), f(3));
    printf("-> %d calls=%d\n", r, calls);
    int a = 5, b;
    b = a++, a += 10;
    printf("%d %d\n", a, b);
    int i, j;
    for (i = 0, j = 10; i < j; i++, j -= 2);
    printf("%d %d\n", i, j);
    return 0;
}

#include <stdio.h>
#define ADD(a, b) ((a) + (b))
#define TWICE(f, x) f(f(x, x), f(x, x))
#define SWAP(t, a, b) do { t tmp_ = (a); (a) = (b); (b) = tmp_; } while (0)
#define FMT(x) #x " = %d\n"
#define SHOW(x) printf(FMT(x), (x))
#define EMPTY
#define PASTE3(a, b, c) a##b##c
#define VERSION 3
#define IS_NEW (VERSION >= 2)
#ifndef GUARD_H
#define GUARD_H
int guarded = 1;
#endif
#ifndef GUARD_H
int guarded = 2;
#endif
#define FOREACH(i, n) for (int i = 0; i < (n); i++)
#define MIN(a,b) ((a)<(b)?(a):(b))
int main(void) {
    printf("%d\n", TWICE(ADD, 3));
    int p = 1, q = 2;
    if (p < q) SWAP(int, p, q); else puts("no");
    printf("%d %d\n", p, q);
    SHOW(p * 10 + q);
    int PASTE3(v, a, r) = 9 EMPTY;
    printf("%d %d\n", var, guarded);
#if IS_NEW && defined(VERSION) && VERSION * 2 == 6
    puts("version ok");
#endif
#if 0
    this is not compiled at all
#endif
    int total = 0;
    FOREACH(k, 5) total += k;
    printf("%d %d\n", total, MIN(MIN(5, 3), MIN(9, 4)));
    printf("%s\n", __func__);
    return 0;
}

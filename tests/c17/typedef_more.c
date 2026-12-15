#include <stdio.h>
typedef unsigned long long u64;
typedef int Matrix[2][2];
typedef struct Pair { int first, second; } Pair;
typedef Pair *PairPtr;
typedef char Name[16];
typedef double (*MathFn)(double);
double twice(double x) { return 2 * x; }
int main(void) {
    u64 big = 1ULL << 63;
    printf("%llu\n", big);
    Matrix m = {{1, 2}, {3, 4}};
    printf("%d\n", m[1][0]);
    Pair p = {1, 2};
    PairPtr pp = &p;
    pp->second = 20;
    printf("%d %d\n", p.first, p.second);
    Name n = "typedef";
    printf("%s %d\n", n, (int)sizeof(Name));
    MathFn f = twice;
    printf("%.1f\n", f(2.25));
    return 0;
}

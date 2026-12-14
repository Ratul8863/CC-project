#include <stdio.h>
typedef struct { int num, den; } Frac;
int gcd(int a, int b) { if (a < 0) a = -a; if (b < 0) b = -b; while (b) { int t = a % b; a = b; b = t; } return a; }
Frac mk(int n, int d) { int g = gcd(n, d); Frac f = {n / g, d / g}; if (f.den < 0) { f.num = -f.num; f.den = -f.den; } return f; }
Frac add(Frac a, Frac b) { return mk(a.num * b.den + b.num * a.den, a.den * b.den); }
Frac mul(Frac a, Frac b) { return mk(a.num * b.num, a.den * b.den); }
Frac harmonic(int n) { return n == 1 ? mk(1, 1) : add(harmonic(n - 1), mk(1, n)); }
int main(void) {
    Frac h = harmonic(10);
    printf("%d/%d\n", h.num, h.den);
    Frac p = mul(mk(3, -4), mk(-8, 9));
    printf("%d/%d\n", p.num, p.den);
    Frac arr[3] = {mk(1, 2), mk(2, 4), mk(5, 10)};
    Frac s = arr[0];
    for (int i = 1; i < 3; i++) s = add(s, arr[i]);
    printf("%d/%d\n", s.num, s.den);
    Frac c = 1 ? mk(1, 3) : mk(1, 5);
    printf("%d/%d\n", c.num, c.den);
    return 0;
}

#include <stdio.h>
int is_even(unsigned n);
int is_odd(unsigned n) { return n == 0 ? 0 : is_even(n - 1); }
int is_even(unsigned n) { return n == 0 ? 1 : is_odd(n - 1); }
int depth(int n) { return n == 0 ? 0 : 1 + depth(n - 1); }
int collatz(long long n) { int s = 0; while (n != 1) { n = n % 2 ? 3 * n + 1 : n / 2; s++; } return s; }
int main(void) {
    printf("%d %d %d\n", is_even(10), is_odd(7), is_even(1001));
    printf("%d\n", depth(10000));
    int best = 0, arg = 0;
    for (int i = 1; i < 10000; i++) { int c = collatz(i); if (c > best) { best = c; arg = i; } }
    printf("%d %d\n", arg, best);
    return 0;
}

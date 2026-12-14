#include <stdio.h>
int moves = 0;
void hanoi(int n, char from, char to, char via) {
    if (n == 0) return;
    hanoi(n - 1, from, via, to);
    moves++;
    if (n == 3) printf("move disk 3 %c->%c\n", from, to);
    hanoi(n - 1, via, to, from);
}
void permute(char *s, int l, int r) {
    if (l == r) { printf("%s ", s); return; }
    for (int i = l; i <= r; i++) {
        char t = s[l]; s[l] = s[i]; s[i] = t;
        permute(s, l + 1, r);
        t = s[l]; s[l] = s[i]; s[i] = t;
    }
}
int gcd(int a, int b) { return b == 0 ? a : gcd(b, a % b); }
long long fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
int ackermann(int m, int n) { if (m == 0) return n + 1; if (n == 0) return ackermann(m - 1, 1); return ackermann(m - 1, ackermann(m, n - 1)); }
int sumdigits(int n) { return n < 10 ? n : n % 10 + sumdigits(n / 10); }
int power(int b, int e) { if (e == 0) return 1; int h = power(b, e / 2); return e % 2 ? h * h * b : h * h; }
int main(void) {
    hanoi(4, 'A', 'C', 'B');
    printf("moves=%d\n", moves);
    char s[] = "abc";
    permute(s, 0, 2);
    printf("\n%d %lld %d %d %d\n", gcd(1071, 462), fib(40), ackermann(2, 3), sumdigits(98765), power(3, 13));
    return 0;
}

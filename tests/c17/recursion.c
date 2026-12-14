#include <stdio.h>
long long fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
int ackermann(int m, int n) {
    if (m == 0) return n + 1;
    if (n == 0) return ackermann(m - 1, 1);
    return ackermann(m - 1, ackermann(m, n - 1));
}
void hanoi(int n, char a, char b, char c, int *moves) { if (n == 0) return; hanoi(n - 1, a, c, b, moves); (*moves)++; hanoi(n - 1, c, b, a, moves); }
int main(void) {
    int moves = 0;
    hanoi(5, 'A', 'B', 'C', &moves);
    printf("%lld %d %d %d\n", fact(15), fib(20), ackermann(2, 3), moves);
    return 0;
}

#include <stdio.h>
int is_armstrong(int n) { int s = 0, t = n; while (t) { int d = t % 10; s += d * d * d; t /= 10; } return s == n; }
int is_perfect(int n) { int s = 1; for (int i = 2; i * i <= n; i++) if (n % i == 0) { s += i; if (i != n / i) s += n / i; } return n > 1 && s == n; }
void to_binary(unsigned n, char *out) {
    char tmp[33]; int k = 0;
    if (!n) tmp[k++] = '0';
    while (n) { tmp[k++] = '0' + (n & 1); n >>= 1; }
    for (int i = 0; i < k; i++) out[i] = tmp[k - 1 - i];
    out[k] = '\0';
}
long long factorial(int n) { long long f = 1; for (int i = 2; i <= n; i++) f *= i; return f; }
int main(void) {
    for (int i = 100; i < 1000; i++) if (is_armstrong(i)) printf("%d ", i);
    printf("\n");
    for (int i = 1; i < 10000; i++) if (is_perfect(i)) printf("%d ", i);
    printf("\n");
    char b[40];
    to_binary(37, b);
    printf("%s\n", b);
    printf("%lld\n", factorial(20));
    int lcm = 1;
    for (int i = 1; i <= 10; i++) { int a = lcm, c = i; while (c) { int t = a % c; a = c; c = t; } lcm = lcm / a * i; }
    printf("%d\n", lcm);
    return 0;
}

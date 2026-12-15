#include <stdio.h>
int main(void) {
    long long n;
    int cases = 0;
    while (scanf("%lld", &n) == 1) {
        long long m = n < 0 ? -n : n;
        int s = 0, d = 0;
        do { s += m % 10; m /= 10; d++; } while (m);
        printf("%lld: digits=%d sum=%d\n", n, d, s);
        cases++;
    }
    printf("%d cases\n", cases);
    return 0;
}

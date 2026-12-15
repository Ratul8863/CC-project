#include <stdio.h>
int main(void) {
    int i = 5;
    int a = i++ + 1;
    int b = ++i * 2;
    printf("%d %d %d\n", a, b, i);
    int x = 10;
    x += 5; x -= 3; x *= 2; x /= 4; x %= 4;
    printf("%d\n", x);
    int y = 7;
    y <<= 2; y |= 1; y &= ~4; y ^= 0xff; y >>= 1;
    printf("%d\n", y);
    int t = (1, 2, 3);
    printf("%d\n", t);
    int m = 3 > 2 ? 10 : 20;
    int n = 0 ? 1 : 0 ? 2 : 3;
    printf("%d %d\n", m, n);
    printf("%d %d %d\n", 1 + 2 * 3, (1 + 2) * 3, 10 - 4 - 3);
    printf("%d %d\n", 1 < 2 == 1, !0 + !5);
    printf("%d %d\n", 5 & 3 | 8, 5 ^ 3 & 1);
    int k = 0;
    int r = (k++ || k++) && k++;
    printf("%d %d\n", r, k);
    int arr[3] = {1, 2, 3}, *p = arr;
    int v = *p++;
    printf("%d %d\n", v, *p);
    printf("%d\n", -(-3) - -2);
    int z = 0;
    z = z++ ;
    (void)z;
    int q = 017 + 0x10;
    printf("%d\n", q);
    return 0;
}

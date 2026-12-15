#include <stdio.h>
int main(void) {
    int n = 12345, rev = 0;
    do { rev = rev * 10 + n % 10; n /= 10; } while (n > 0);
    printf("%d\n", rev);
    int i = 0;
    do { i++; } while (0);
    printf("%d\n", i);
    int x = 0;
loop:
    x++;
    if (x < 5) goto loop;
    printf("%d\n", x);
    for (int a = 0; a < 3; a++)
        for (int b = 0; b < 3; b++)
            if (a * b == 2) { printf("found %d %d\n", a, b); goto done; }
done:
    puts("done");
    int k = 0;
    while (1) { if (++k >= 4) break; }
    for (;;) { k++; if (k > 6) break; else continue; }
    printf("%d\n", k);
    return 0;
}

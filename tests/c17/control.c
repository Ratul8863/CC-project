#include <stdio.h>
const char *name(int d) {
    switch (d) {
    case 0: return "zero";
    case 1:
    case 2: return "small";
    default: return "big";
    }
}
int main(void) {
    int i = 0, s = 0;
    do { s += i; i++; } while (i < 5);
    printf("%d %s %s %s\n", s, name(0), name(2), name(9));
    int k = 0;
again:
    k++;
    if (k < 3) goto again;
    int fallthrough = 0;
    switch (2) { case 1: fallthrough += 1; case 2: fallthrough += 2; case 3: fallthrough += 3; break; case 4: fallthrough += 100; }
    for (int x = 0; x < 10; x++) { if (x % 2) continue; if (x > 6) break; s += x; }
    printf("%d %d %d\n", k, fallthrough, s);
    int t = 5 > 3 ? 10 : 20;
    printf("%d %d\n", t, (1, 2, 3));
    return 0;
}

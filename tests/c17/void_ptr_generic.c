#include <stdio.h>
#include <string.h>
void swap_any(void *a, void *b, size_t n) {
    unsigned char tmp[64];
    memcpy(tmp, a, n); memcpy(a, b, n); memcpy(b, tmp, n);
}
int main(void) {
    int x = 1, y = 2;
    swap_any(&x, &y, sizeof x);
    double p = 1.5, q = 2.5;
    swap_any(&p, &q, sizeof p);
    printf("%d %d %.1f %.1f\n", x, y, p, q);
    void *vp = &x;
    int *ip = vp;
    printf("%d\n", *ip);
    char buf[8];
    memcpy(buf, "abcdefg", 8);
    printf("%s %d\n", buf, memcmp(buf, "abc", 3));
    return 0;
}

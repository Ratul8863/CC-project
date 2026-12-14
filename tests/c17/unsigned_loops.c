#include <stdio.h>
#include <string.h>
int main(void) {
    for (unsigned i = 3; i-- > 0;) printf("%u ", i);
    printf("\n");
    size_t n = strlen("hello");
    for (size_t i = n; i > 0; i--) putchar("hello"[i - 1]);
    printf("\n%zu\n", n);
    unsigned char c = 250;
    int iters = 0;
    while (c != 4) { c++; iters++; }
    printf("%d\n", iters);
    unsigned total = 0;
    for (unsigned k = 0; k < 100000; k++) total += k;
    printf("%u\n", total);
    return 0;
}

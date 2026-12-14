#include <stdio.h>
#include <stdbool.h>
#include <limits.h>
#define SQUARE(x) ((x) * (x))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define STR(x) #x
#define CAT(a, b) a##b
#define N 3
#if N > 2
#define MODE "big"
#else
#define MODE "small"
#endif
int main(void) {
    bool ok = true;
    int CAT(var, 1) = 11;
    printf("%d %d %s %s %d %d\n", SQUARE(N + 1), MAX(4, 9), STR(a + b), MODE, var1, ok);
    printf("%d %d %d\n", INT_MAX, CHAR_BIT, __LINE__);
#ifdef UNDEFINED_THING
    printf("never\n");
#endif
    return 0;
}

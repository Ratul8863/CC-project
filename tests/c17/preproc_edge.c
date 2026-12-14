#include <stdio.h>
#pragma once
#pragma GCC optimize("O0")
#define STR(x) #x
#define XSTR(x) STR(x)
#define EMPTYARG() 42
#define LONGMAC(a, b) \
    ((a) * 10 + \
     (b))
#define CALL(f, ...) f(__VA_ARGS__)
#define NUM 7 /* trailing comment */ + 1
#define PAREN (NUM)
#define LIST(...) #__VA_ARGS__
#define ID(x) x
#define CONCAT(a, b) a ## b
#define TEN 10
int main(void) {
    printf("%s\n", STR("a\"b" 'c'));
    printf("%s|%s\n", XSTR(NUM), STR(  spaced   out  ));
    printf("%d %d\n", EMPTYARG(), LONGMAC(3, 4));
    printf("%d\n", CALL(printf, "%s %d ", "va", 5));
    printf("%d %d\n", NUM * 2, PAREN * 2);
    printf("%s\n", LIST(a, b,   c));
    printf("%d\n", ID(ID(ID(5))));
    printf("%d\n", CONCAT(TE, N));
#if 'A' == 65 && -1 > 0u
    puts("pp unsigned ok");
#endif
#if defined(__STDC__) && __STDC_VERSION__ >= 201710L
    puts("stdc17");
#endif
#if (2 + 3) * 4 == 20 && !defined(NOPE) && (1 ? 2 : 3) == 2
    puts("pp arith ok");
#endif
#ifdef __STDC_HOSTED__
    printf("hosted=%d\n", __STDC_HOSTED__);
#endif
    printf("%d\n", __LINE__);
#line 100
    printf("%d\n", __LINE__);
    return 0;
}

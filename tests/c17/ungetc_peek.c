#include <stdio.h>
#include <ctype.h>
int read_int(int *out) {
    int c, v = 0, sign = 1, any = 0;
    while ((c = getchar()) != EOF && isspace(c));
    if (c == '-') { sign = -1; c = getchar(); }
    while (c != EOF && isdigit(c)) { v = v * 10 + (c - '0'); any = 1; c = getchar(); }
    if (c != EOF) ungetc(c, stdin);
    *out = sign * v;
    return any;
}
int main(void) {
    int v, total = 0;
    while (read_int(&v)) { total += v; int c = getchar(); if (c == ',') continue; if (c != EOF) ungetc(c, stdin); }
    printf("total=%d\n", total);
    int r = scanf("%d", &v);
    printf("scanf at eof=%d\n", r);
    return 0;
}

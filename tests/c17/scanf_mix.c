#include <stdio.h>
int main(void) {
    int i; char c; float f; double d; char word[32];
    if (scanf("%d", &i) != 1) return 1;
    if (scanf(" %c", &c) != 1) return 2;
    if (scanf("%f %lf", &f, &d) != 2) return 3;
    if (scanf("%31s", word) != 1) return 4;
    printf("i=%d c=%c f=%.2f d=%.3f word=%s\n", i, c, f, d, word);
    return 0;
}

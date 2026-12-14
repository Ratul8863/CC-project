#include <stdio.h>
int main(void) {
    int c, lines = 0, chars = 0, digits = 0;
    while ((c = getchar()) != EOF) {
        chars++;
        if (c == '\n') lines++;
        if (c >= '0' && c <= '9') digits++;
    }
    printf("lines=%d chars=%d digits=%d\n", lines, chars, digits);
    return 0;
}

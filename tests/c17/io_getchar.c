#include <stdio.h>
#include <ctype.h>
int main(void) {
    int c, letters = 0, digits = 0;
    while ((c = getchar()) != EOF) {
        if (isalpha(c)) { letters++; putchar(toupper(c)); }
        else if (isdigit(c)) { digits++; putchar(c); }
        else putchar(c);
    }
    printf("letters=%d digits=%d\n", letters, digits);
    return 0;
}

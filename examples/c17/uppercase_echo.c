#include <stdio.h>
#include <ctype.h>

int main(void) {
    int c;
    int count = 0;
    while ((c = getchar()) != EOF) {
        putchar(toupper(c));
        if (isalpha(c)) {
            count++;
        }
    }
    printf("letters: %d\n", count);
    return 0;
}

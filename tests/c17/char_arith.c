#include <stdio.h>
int main(void) {
    char c = 'A';
    for (int i = 0; i < 5; i++) putchar(c + i);
    putchar('\n');
    char lower = 'g';
    printf("%c %d\n", lower - 32, lower - 'a');
    char d = '7';
    printf("%d\n", d - '0' + 1);
    char s = -5;
    unsigned char uc = 250;
    uc += 10;
    printf("%d %d\n", s, uc);
    printf("%d\n", 'z' - 'a' + 1);
    return 0;
}

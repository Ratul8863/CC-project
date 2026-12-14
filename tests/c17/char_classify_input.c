#include <stdio.h>
#include <ctype.h>
int main(void) {
    int c, words = 0, in_word = 0, upper = 0;
    long sum_digits = 0;
    while ((c = getchar()) != EOF) {
        if (isdigit(c)) sum_digits += c - '0';
        if (isupper(c)) upper++;
        if (isalpha(c)) { if (!in_word) { words++; in_word = 1; } }
        else in_word = 0;
        putchar(islower(c) ? toupper(c) : isupper(c) ? tolower(c) : c);
    }
    printf("words=%d upper=%d digitsum=%ld\n", words, upper, sum_digits);
    return 0;
}

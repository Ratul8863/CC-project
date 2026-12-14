#include <stdio.h>
#include <ctype.h>
int main(void) {
    const char *s = "Hello, World 42!";
    int up = 0, lo = 0, dig = 0, sp = 0, pu = 0;
    for (const char *p = s; *p; p++) {
        if (isupper(*p)) up++;
        if (islower(*p)) lo++;
        if (isdigit(*p)) dig++;
        if (isspace(*p)) sp++;
        if (ispunct(*p)) pu++;
    }
    printf("%d %d %d %d %d\n", up, lo, dig, sp, pu);
    for (const char *p = s; *p; p++) putchar(tolower(*p));
    putchar('\n');
    printf("%d %d %d\n", isalpha('z') != 0, isalnum('_') != 0, isxdigit('F') != 0);
    return 0;
}

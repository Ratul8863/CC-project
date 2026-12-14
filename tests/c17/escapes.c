#include <stdio.h>
#include <string.h>
int main(void) {
    printf("tab:\t|\n");
    printf("backslash \\ quote \" apos \' q\?\n");
    printf("%s\n", "\x41\x42\103\104");
    printf("%d %d %d %d\n", '\n', '\0', '\'', '\\');
    char s[] = "ab\0cd";
    printf("%d %d\n", (int)sizeof s, (int)strlen(s));
    printf("%d\n", '\377');
    printf("%d\n", "\xff"[0]);
    char five[5] = "hello";
    printf("%c%c\n", five[0], five[4]);
    printf("%s\n", "multi"
                   "line"
                   " join");
    printf("%c\n", 321);
    return 0;
}

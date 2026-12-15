#include <stdio.h>
int main(void) {
    const char *s = "hello";
    char buf[] = "world";
    printf("%s, %s!\n", s, buf);
    printf("[%10s] [%-10s] [%.3s]\n", s, s, buf);
    printf("%s\n", "literal" " concat");
    puts("puts line");
    printf("%c\n", s[1]);
    printf("%d\n", (int)sizeof(buf));
    return 0;
}

#include <stdio.h>
#include <string.h>
int main(void) {
    char a[64] = "Hello";
    char b[32];
    strcpy(b, " World");
    strcat(a, b);
    printf("%s %d\n", a, (int)strlen(a));
    printf("%d %d %d\n", strcmp("abc", "abd") < 0, strcmp("b", "a") > 0, strcmp("x", "x"));
    printf("%d\n", strncmp("hello", "help", 3));
    char *p = strchr(a, 'W');
    printf("%s\n", p ? p : "none");
    printf("%s\n", strstr(a, "lo W"));
    char line[] = "the quick,brown fox";
    for (char *tok = strtok(line, " ,"); tok; tok = strtok(NULL, " ,")) printf("[%s]", tok);
    printf("\n");
    char c[16];
    strncpy(c, "abcdefgh", 3);
    c[3] = '\0';
    printf("%s\n", c);
    memset(c, 'z', 4); c[4] = 0;
    printf("%s\n", c);
    return 0;
}

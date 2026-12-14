#include <stdio.h>
#include <string.h>
int my_len(const char *s) { int n = 0; while (*s++) n++; return n; }
void reverse(char *s) {
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) { char t = s[i]; s[i] = s[j]; s[j] = t; i++; j--; }
}
int main(void) {
    char buf[64];
    char name[] = "compiler";
    strcpy(buf, "hello");
    strcat(buf, ", world");
    printf("%s (%d) %d\n", buf, (int)strlen(buf), my_len(name));
    reverse(name);
    printf("%s\n", name);
    printf("%d %d %d\n", strcmp("abc", "abd") < 0, strcmp("b", "a") > 0, strncmp("abcx", "abcy", 3));
    const char *p = strchr(buf, 'w');
    printf("%s|%c|%d\n", p, *(p + 1), (int)(p - buf));
    char word[16];
    sscanf("token 99", "%s", word);
    printf("[%s] sizeof(name)=%d\n", word, (int)sizeof(name));
    return 0;
}

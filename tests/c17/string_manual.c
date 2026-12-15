#include <stdio.h>
#include <string.h>
#include <ctype.h>
void reverse(char *s) {
    int n = strlen(s);
    for (int i = 0, j = n - 1; i < j; i++, j--) { char t = s[i]; s[i] = s[j]; s[j] = t; }
}
int is_pal(const char *s) {
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) if (s[i++] != s[j--]) return 0;
    return 1;
}
int words(const char *s) {
    int n = 0, in = 0;
    for (; *s; s++) {
        if (isspace((unsigned char)*s)) in = 0;
        else if (!in) { in = 1; n++; }
    }
    return n;
}
int mylen(const char *s) { const char *p = s; while (*p) p++; return p - s; }
int main(void) {
    char s[] = "compiler";
    reverse(s);
    printf("%s\n", s);
    printf("%d %d\n", is_pal("racecar"), is_pal("hello"));
    printf("%d\n", words("  the cat  sat on\tthe mat "));
    printf("%d\n", mylen("twelve chars"));
    char up[] = "Mixed Case 123";
    for (int i = 0; up[i]; i++) up[i] = toupper(up[i]);
    printf("%s\n", up);
    int vowels = 0;
    for (const char *p = "education"; *p; p++) if (strchr("aeiou", *p)) vowels++;
    printf("%d\n", vowels);
    return 0;
}

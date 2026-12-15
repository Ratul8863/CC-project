#include <stdio.h>
int count_char(const char *s, char c) { int n = 0; while (*s) if (*s++ == c) n++; return n; }
void squeeze(char *s, char c) { char *w = s; for (; *s; s++) if (*s != c) *w++ = *s; *w = '\0'; }
const char *skip_ws(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }
void trim_right(char *s) { char *e = s; while (*e) e++; while (e > s && e[-1] == ' ') *--e = '\0'; }
int main(void) {
    printf("%d\n", count_char("mississippi", 's'));
    char s[] = "a-b-c--d";
    squeeze(s, '-');
    printf("%s\n", s);
    printf("[%s]\n", skip_ws("   \t indented"));
    char t[] = "trailing    ";
    trim_right(t);
    printf("[%s]\n", t);
    const char *words = "alpha beta gamma";
    const char *p = words;
    int len = 0;
    while (*p && *p != ' ') { p++; len++; }
    printf("%.*s %d\n", len, words, len);
    return 0;
}

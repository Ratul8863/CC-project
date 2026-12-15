#include <stdio.h>
#include <stdlib.h>
#include <string.h>
char *join(const char **parts, int n, const char *sep) {
    size_t len = 1;
    for (int i = 0; i < n; i++) len += strlen(parts[i]) + (i ? strlen(sep) : 0);
    char *out = malloc(len);
    out[0] = '\0';
    for (int i = 0; i < n; i++) { if (i) strcat(out, sep); strcat(out, parts[i]); }
    return out;
}
char *dup(const char *s) { char *d = malloc(strlen(s) + 1); strcpy(d, s); return d; }
int main(void) {
    const char *parts[] = {"one", "two", "three"};
    char *j = join(parts, 3, ", ");
    printf("%s (%d)\n", j, (int)strlen(j));
    free(j);
    char **words = malloc(3 * sizeof(char *));
    words[0] = dup("x"); words[1] = dup("yy"); words[2] = dup("zzz");
    for (int i = 2; i >= 0; i--) { printf("%s ", words[i]); free(words[i]); }
    free(words);
    printf("\n");
    return 0;
}

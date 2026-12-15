#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
int main(void) {
    char buf[64];
    char **lines = NULL;
    int n = 0, cap = 0;
    while (fgets(buf, sizeof buf, stdin)) {
        buf[strcspn(buf, "\r\n")] = 0;
        if (!buf[0]) continue;
        if (n == cap) { cap = cap ? cap * 2 : 2; lines = realloc(lines, cap * sizeof *lines); }
        lines[n] = malloc(strlen(buf) + 1);
        strcpy(lines[n++], buf);
    }
    qsort(lines, n, sizeof *lines, cmp);
    for (int i = 0; i < n; i++) { printf("%d. %s\n", i + 1, lines[i]); free(lines[i]); }
    free(lines);
    return 0;
}

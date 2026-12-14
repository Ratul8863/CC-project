#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *join(const char *a, const char *b) {
    size_t n = strlen(a) + strlen(b) + 2;
    char *s = malloc(n);
    if (s == NULL) {
        return NULL;
    }
    strcpy(s, a);
    strcat(s, " ");
    strcat(s, b);
    return s;
}

int main(void) {
    char *text = join("online", "compiler");
    if (text == NULL) {
        return 1;
    }
    printf("%s (%zu chars)\n", text, strlen(text));
    free(text);
    return 0;
}

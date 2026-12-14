#include <stdio.h>
#include <string.h>
int main(void) {
    char line[100];
    int n = 0;
    while (fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\n")] = '\0';
        n++;
        printf("%d: '%s' (%d)\n", n, line, (int)strlen(line));
    }
    fprintf(stderr, "this goes to stderr\n");
    return 0;
}

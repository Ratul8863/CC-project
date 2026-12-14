#include <stdio.h>
int main(void) {
    int n = printf("hello\n");
    printf("%d\n", n);
    printf("[%5.2s]\n", "abcdef");
    printf("[%-6c][%3c]\n", 'x', 'y');
    printf("[%.0d][%.3d][%5.3d]\n", 0, 7, 7);
    printf("[%x][%#X][%08.3f]\n", 0, 3054, 3.14159);
    printf("%s %s\n", 1 > 0 ? "yes" : "no", 0 ? "yes" : "no");
    fputs("fputs line\n", stdout);
    fprintf(stdout, "%s=%d\n", "fprintf", 5);
    putc('p', stdout); putchar('\n');
    printf("%zu %zu\n", sizeof(int), sizeof(double));
    printf("%%d literal and %c\n", '%');
    printf("%5s|%-5s|\n", "", "ab");
    printf("%ld\n", 123456789L);
    printf("%i %+i\n", -0, 0);
    return 0;
}

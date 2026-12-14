#include <stdio.h>
int main(void) {
    int n, i, total = 0;
    scanf("%d", &n);
    for (i = 0; i < n; i++) {
        int x;
        scanf("%d", &x);
        total += x;
    }
    printf("n=%d total=%d avg=%.2f\n", n, total, (double)total / n);
    printf("%5d|%-5d|%05d\n", 42, 42, 42);
    printf("%c%c%c\n", 'O', 'K', '!');
    printf("%x %X %o %u\n", 255, 255, 8, 4000000000u);
    printf("%s and %s\n", "str", "ing");
    fprintf(stderr, "this goes to stderr\n");
    return 3;
}

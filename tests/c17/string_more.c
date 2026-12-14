#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int main(void) {
    const char *path = "/usr/local/bin/tool";
    printf("%s\n", strrchr(path, '/') + 1);
    char buf[32] = "abc";
    strncat(buf, "defghij", 3);
    printf("%s\n", buf);
    char mv[] = "1234567890";
    memmove(mv + 2, mv, 5);
    printf("%s\n", mv);
    printf("%d %d\n", atoi("-42"), atoi("   17x"));
    char *end;
    double d = strtod("2.5e3xyz", &end);
    printf("%.1f %s\n", d, end);
    printf("%lu\n", (unsigned long)strspn("aaabbc", "ab"));
    char csv[] = "a,,b;c";
    int n = 0;
    for (char *t = strtok(csv, ",;"); t; t = strtok(NULL, ",;")) n++;
    printf("%d\n", n);
    char word[] = "Programming";
    int counts[256] = {0};
    for (char *p = word; *p; p++) counts[(unsigned char)*p]++;
    for (int c = 0; c < 256; c++) if (counts[c] > 1) printf("%c%d ", c, counts[c]);
    printf("\n");
    return 0;
}

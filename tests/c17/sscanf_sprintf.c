#include <stdio.h>
int main(void) {
    char buf[64];
    int n = sprintf(buf, "%d-%s-%.1f", 7, "x", 2.25);
    printf("%s %d\n", buf, n);
    int a, b; char w[16];
    int got = sscanf("10 20 word", "%d %d %15s", &a, &b, w);
    printf("%d %d %d %s\n", got, a, b, w);
    snprintf(buf, 6, "%s", "truncate me");
    printf("[%s]\n", buf);
    return 0;
}

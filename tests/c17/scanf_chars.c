#include <stdio.h>
int main(void) {
    char a, b, c;
    scanf("%c%c%c", &a, &b, &c);
    printf("[%c][%c][%c]\n", a, b, c);
    char line[64];
    scanf(" %63[^\n]", line);
    printf("line=<%s>\n", line);
    int h, m;
    if (scanf("%d:%d", &h, &m) == 2) printf("%02d:%02d -> %d min\n", h, m, h * 60 + m);
    unsigned x; long long big;
    scanf("%x %lld", &x, &big);
    printf("%u %lld\n", x, big);
    return 0;
}

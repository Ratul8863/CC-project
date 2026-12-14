#include <stdio.h>
#include <stdlib.h>
void check(int ok) { if (!ok) { printf("check failed\n"); exit(3); } }
int main(void) {
    srand(1);
    int inrange = 1;
    for (int i = 0; i < 100; i++) { int r = rand() % 6 + 1; if (r < 1 || r > 6) inrange = 0; }
    printf("dice in range: %d\n", inrange);
    printf("%d %d\n", abs(-9), atoi("123abc"));
    printf("%.2f\n", atof("3.75"));
    char *end;
    long v = strtol("0x1f rest", &end, 16);
    printf("%ld [%s]\n", v, end);
    check(1);
    printf("before exit\n");
    fflush(stdout);
    check(0);
    printf("not reached\n");
    return 0;
}

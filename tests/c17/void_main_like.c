#include <stdio.h>
static void banner(const char *s) { printf("== %s ==\n", s); }
int main(void) {
    banner("start");
    int scores[] = {88, 92, 79};
    int best = scores[0];
    for (int i = 1; i < 3; i++) best = scores[i] > best ? scores[i] : best;
    printf("best %d\n", best);
    banner("end");
    return 0;
}

#include <stdio.h>
const char *classify(long long v) {
    switch (v) {
    case -1: return "minus one";
    case 0: return "zero";
    case 1000000000000LL: return "trillion";
    case 'A': return "letter A";
    case 255: return "max byte";
    default: return "other";
    }
}
int weekday(int d) {
    switch (d) {
    case 0: case 6: return 0;
    case 1: case 2: case 3: case 4: case 5: return 1;
    }
    return -1;
}
int main(void) {
    long long vals[] = {-1, 0, 1000000000000LL, 65, 255, 7};
    for (int i = 0; i < 6; i++) printf("%s\n", classify(vals[i]));
    for (int d = 0; d < 8; d++) printf("%d", weekday(d));
    printf("\n");
    unsigned char uc = 200;
    switch (uc) { case 200: puts("uc 200"); break; default: puts("no"); }
    char sc = -56;
    switch (sc) { case -56: puts("sc -56"); break; default: puts("no"); }
    int big = 0;
    for (int i = 0; i < 40; i++) {
        switch (i) {
        case 1: case 3: case 5: case 7: case 11: case 13: case 17: case 19: case 23: case 29: case 31: case 37: big += i; break;
        case 2: big += 100; break;
        default: break;
        }
    }
    printf("%d\n", big);
    return 0;
}

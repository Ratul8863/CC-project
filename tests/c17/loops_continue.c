#include <stdio.h>
int main(void) {
    int i = 0, sum = 0;
    do {
        i++;
        if (i % 2) continue;
        sum += i;
    } while (i < 10);
    printf("%d %d\n", i, sum);
    int odd = 0;
    for (int k = 0; k < 20; k++) {
        switch (k % 4) {
        case 0: continue;
        case 1: odd++; break;
        default: break;
        }
        odd += 10;
    }
    printf("%d\n", odd);
    int found = 0, r, c;
    for (r = 0; r < 5 && !found; r++)
        for (c = 0; c < 5; c++)
            if (r * c == 6) { found = 1; break; }
    printf("%d %d %d\n", found, r, c);
    int w = 100;
    while (w > 1) w = w % 2 ? 3 * w + 1 : w / 2;
    printf("%d\n", w);
    return 0;
}

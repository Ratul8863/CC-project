#include <stdio.h>
#include <stdlib.h>
void level3(int v) { if (v > 2) { printf("fatal at %d\n", v); exit(42); } }
void level2(int v) { level3(v + 1); printf("l2 %d\n", v); }
int main(void) {
    for (int i = 0; i < 5; i++) level2(i);
    printf("unreachable\n");
    return 0;
}

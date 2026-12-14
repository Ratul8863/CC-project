#include <stdio.h>
#include <stdlib.h>
int main(void) {
    int cap = 2, len = 0;
    int *v = malloc(cap * sizeof(int));
    for (int i = 1; i <= 20; i++) {
        if (len == cap) {
            cap *= 2;
            int *nv = realloc(v, cap * sizeof(int));
            if (!nv) { free(v); return 1; }
            v = nv;
        }
        v[len++] = i * i;
    }
    printf("len=%d cap=%d last=%d\n", len, cap, v[len - 1]);
    long long s = 0;
    for (int i = 0; i < len; i++) s += v[i];
    printf("sum=%lld\n", s);
    free(v);
    return 0;
}

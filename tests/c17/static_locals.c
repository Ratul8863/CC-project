#include <stdio.h>
const char *ordinal(int n) {
    static char buf[16];
    const char *suf = "th";
    if (n % 100 < 11 || n % 100 > 13) {
        if (n % 10 == 1) suf = "st"; else if (n % 10 == 2) suf = "nd"; else if (n % 10 == 3) suf = "rd";
    }
    sprintf(buf, "%d%s", n, suf);
    return buf;
}
int *counter_array(void) { static int arr[3]; arr[0]++; arr[2] += 2; return arr; }
struct Stats { int calls; double total; };
struct Stats *record(double v) { static struct Stats s = {0, 0.0}; s.calls++; s.total += v; return &s; }
int main(void) {
    int ns[] = {1, 2, 3, 4, 11, 12, 13, 21, 22, 101, 111};
    for (int i = 0; i < 11; i++) printf("%s ", ordinal(ns[i]));
    printf("\n");
    counter_array(); int *a = counter_array();
    printf("%d %d %d\n", a[0], a[1], a[2]);
    record(1.5); record(2.5); struct Stats *s = record(3);
    printf("%d %.1f\n", s->calls, s->total);
    return 0;
}

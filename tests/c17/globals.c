#include <stdio.h>
int counter;
int table[4] = {10, 20, 30, 40};
const char *greeting = "hi";
double ratio = 0.5;
struct Cfg { int id; const char *label; } cfg = {7, "seven"};
static int next_id(void) { static int id = 100; return id++; }
int *ptr_into = &table[2];
int main(void) {
    counter += 3;
    next_id();
    next_id();
    printf("%d %d %s %.1f %d %s %d %d\n", counter, table[3], greeting, ratio, cfg.id, cfg.label, next_id(), *ptr_into);
    return 0;
}

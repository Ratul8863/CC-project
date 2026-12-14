#include <stdio.h>
int counter = 0;
static int hidden = 100;
const int LIMIT = 3;
double rates[3] = {0.5, 1.5, 2.5};
const char *greeting = "hi";
int next_id(void) { static int id = 1000; return id++; }
void bump(void) { counter++; hidden--; }
int calls(void) { static int n; return ++n; }
int main(void) {
    for (int i = 0; i < LIMIT; i++) { bump(); printf("%d ", next_id()); }
    printf("\n%d %d\n", counter, hidden);
    calls(); calls();
    printf("%d\n", calls());
    printf("%.1f %s\n", rates[1] + rates[2], greeting);
    extern int counter;
    printf("%d\n", counter);
    return 0;
}

#include <stdio.h>
#include <stdbool.h>
unsigned long long g = 1.5e19;
bool gb = 0.5;
_Bool gb2 = (_Bool)0.25;
int arr[(_Bool)0.5 + 1];
int main(void) {
    bool lb = 0.5;
    static bool sb = 0.75;
    enum { E = (_Bool)0.5 };
    printf("%llu %d %d %d %d %d %d\n", g, gb, gb2, (int)sizeof arr / (int)sizeof arr[0], lb, sb, E);
    return 0;
}

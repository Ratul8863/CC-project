#include <stdio.h>
#include <stdbool.h>
int main(void) {
    bool b = false;
    b++;
    printf("%d\n", b);
    b = b + 5;
    printf("%d\n", b);
    bool arr[4] = {true, false, 2, 0};
    int count = 0;
    for (int i = 0; i < 4; i++) count += arr[i];
    printf("%d %d\n", count, (int)sizeof arr);
    bool x = 0.5;
    bool y = (bool)0.0;
    printf("%d %d %d\n", x, y, !x);
    bool z = &count;
    printf("%d\n", z);
    printf("%d\n", true + true);
    return 0;
}

#include <stdio.h>
enum Level { LOW = -1, MID, HIGH = 10, MAX = HIGH * 2 + MID };
enum Dir { N, E, S, W, DIR_COUNT };
const char *dir_names[DIR_COUNT] = {"N", "E", "S", "W"};
enum Dir turn_right(enum Dir d) { return (d + 1) % DIR_COUNT; }
int main(void) {
    printf("%d %d %d %d\n", LOW, MID, HIGH, MAX);
    enum Dir d = W;
    for (int i = 0; i < 5; i++) { printf("%s ", dir_names[d]); d = turn_right(d); }
    printf("\n%d\n", (int)sizeof(enum Dir));
    int arr[DIR_COUNT] = {[S] = 7};
    printf("%d\n", arr[2]);
    switch (MAX) { case 20: puts("twenty"); break; default: puts("?"); }
    return 0;
}

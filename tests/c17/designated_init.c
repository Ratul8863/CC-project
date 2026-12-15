#include <stdio.h>
struct Config { int width, height; const char *title; int flags[4]; };
int main(void) {
    struct Config c = {.title = "win", .height = 480, .width = 640, .flags = {[2] = 1}};
    printf("%d %d %s %d %d\n", c.width, c.height, c.title, c.flags[2], c.flags[3]);
    int a[6] = {[4] = 40, [1] = 10, 11};
    for (int i = 0; i < 6; i++) printf("%d ", a[i]);
    printf("\n");
    int b[] = {[3] = 3};
    printf("%d\n", (int)(sizeof b / sizeof b[0]));
    struct Config z = {0};
    printf("%d %d %d\n", z.width, z.title == NULL, z.flags[0]);
    return 0;
}

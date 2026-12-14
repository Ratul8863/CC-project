#include <stdio.h>
struct P { int x, y; };
struct Q { struct P a, b; int m[2][3]; };
struct Q gq = {.b.y = 4, .a = {1, 2}, .m[1][2] = 9, .m[0] = {7}};
int main(void) {
    struct Q q = {.m[1][0] = 5, .a.x = 3, .b = {8, 9}, .m[0][1] = 6};
    printf("%d %d %d %d | %d %d %d %d %d\n", gq.a.x, gq.a.y, gq.b.x, gq.b.y, gq.m[1][2], gq.m[0][0], gq.m[0][1], gq.m[1][0], gq.m[1][1]);
    printf("%d %d %d %d | %d %d %d\n", q.a.x, q.a.y, q.b.x, q.b.y, q.m[1][0], q.m[0][1], q.m[1][2]);
    int grid[3][3] = {[1][1] = 5, [2] = {1, 2, 3}, [0][2] = 4};
    for (int i = 0; i < 3; i++) printf("%d %d %d\n", grid[i][0], grid[i][1], grid[i][2]);
    struct P ps[] = {[2].y = 1};
    printf("%d\n", (int)(sizeof ps / sizeof ps[0]));
    return 0;
}

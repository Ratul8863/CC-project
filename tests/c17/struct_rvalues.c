#include <stdio.h>
typedef struct { int x, y; } V2;
typedef struct { int a[4]; double w; } Box;
V2 mk(int x, int y) { V2 v = {x, y}; return v; }
Box mkbox(int k) { Box b; for (int i = 0; i < 4; i++) b.a[i] = k * i; b.w = k / 2.0; return b; }
V2 addv(V2 p, V2 q) { return mk(p.x + q.x, p.y + q.y); }
int dot(V2 p, V2 q) { return p.x * q.x + p.y * q.y; }
int main(void) {
    printf("%d %d\n", mk(3, 4).x, mk(3, 4).y);
    printf("%d %.1f\n", mkbox(5).a[3], mkbox(3).w);
    printf("%d\n", dot(addv(mk(1, 2), mk(3, 4)), mk(1, 1)));
    int c = 0;
    V2 a = mk(1, 1), b = mk(2, 2);
    V2 r = c ? a : b;
    printf("%d %d\n", r.x, r.y);
    r = (c = 1) ? a : b;
    printf("%d %d\n", r.x, r.y);
    printf("%d\n", (int)sizeof(mkbox(1)));
    V2 arr[3];
    for (int i = 0; i < 3; i++) arr[i] = mk(i, i * i);
    V2 *p = arr;
    p[2] = addv(p[0], p[1]);
    printf("%d %d\n", arr[2].x, arr[2].y);
    Box bx = mkbox(2);
    Box by = bx;
    by.a[0] = 100;
    printf("%d %d\n", bx.a[0], by.a[0]);
    return 0;
}

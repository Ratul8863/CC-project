#include <stdio.h>
struct In { int v[2]; char tag; };
struct Out { struct In in[2]; int count; };
struct Pt { int x, y; };
struct Pt pts[4] = {[1] = {.y = 5}, [3].x = 9};
int main(void) {
    struct Out o = {.in[1].v[0] = 7, .in[0] = {{1, 2}, 'a'}, .count = 2};
    printf("%d %d %c %d %d %d\n", o.in[0].v[0], o.in[0].v[1], o.in[0].tag, o.in[1].v[0], o.in[1].v[1], o.count);
    for (int i = 0; i < 4; i++) printf("(%d,%d) ", pts[i].x, pts[i].y);
    printf("\n");
    struct Out copy = o;
    copy.in[1].v[1] = 99;
    printf("%d %d\n", o.in[1].v[1], copy.in[1].v[1]);
    struct { int a; double b; } anon = {3, 4.5};
    printf("%d %.1f\n", anon.a, anon.b);
    static struct Pt sp[2] = {{1, 2}, {3, 4}};
    sp[0].x += 10;
    printf("%d %d\n", sp[0].x, sp[1].y);
    return 0;
}

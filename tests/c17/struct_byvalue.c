#include <stdio.h>
typedef struct { double x, y; } Point;
typedef struct { Point a, b; } Rect;
typedef struct { int r, g, b; char tag; } Color;
typedef struct { long long big[5]; } Large;
Point add(Point p, Point q) { Point r = {p.x + q.x, p.y + q.y}; return r; }
Point scale(Point p, double k) { p.x *= k; p.y *= k; return p; }
double area(Rect r) { return (r.b.x - r.a.x) * (r.b.y - r.a.y); }
Color mix(Color c1, Color c2) { Color c = {(c1.r + c2.r) / 2, (c1.g + c2.g) / 2, (c1.b + c2.b) / 2, 'm'}; return c; }
Large fill(int k) { Large l; for (int i = 0; i < 5; i++) l.big[i] = (long long)k * i; return l; }
long long total(Large l) { long long s = 0; for (int i = 0; i < 5; i++) s += l.big[i]; return s; }
int main(void) {
    Point p = {1, 2}, q = {3.5, -1};
    Point r = add(p, q);
    printf("%.1f %.1f\n", r.x, r.y);
    Point s = scale(p, 3);
    printf("%.1f %.1f %.1f\n", s.x, s.y, p.x);
    Rect rc = {{0, 0}, {4, 2.5}};
    printf("%.2f\n", area(rc));
    Color c1 = {200, 100, 50, 'a'}, c2 = {100, 50, 25, 'b'};
    Color m = mix(c1, c2);
    printf("%d %d %d %c\n", m.r, m.g, m.b, m.tag);
    Large l = fill(3);
    printf("%lld %lld\n", l.big[4], total(l));
    Point arr[2] = {{1, 1}, {2, 2}};
    arr[0] = arr[1];
    printf("%.1f\n", arr[0].x);
    return 0;
}

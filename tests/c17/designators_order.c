#include <stdio.h>
struct P{int x,y,z;};
union U{int i; float f;};
int main(void){ struct P p = {.y = 5, .x = 3}; struct P q = {.z = 1, .x = 2, 9}; union U u = {.f = 2.0f}; printf("%d %d %d | %d %d %d | %.1f\n", p.x, p.y, p.z, q.x, q.y, q.z, u.f); return 0; }

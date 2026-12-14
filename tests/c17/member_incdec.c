#include <stdio.h>
struct Counter { int count; char tag; double avg; int hist[3]; };
void hit(struct Counter *c, int bucket) { c->count++; ++c->hist[bucket]; c->avg += 0.5; }
int main(void) {
    struct Counter c = {0, 'a', 0.0, {0}};
    struct Counter *p = &c;
    hit(p, 1); hit(p, 1); hit(p, 2);
    p->tag++;
    (*p).hist[0] += 7;
    int old = p->count--;
    printf("%d %d %c %.1f %d %d %d\n", old, c.count, c.tag, c.avg, c.hist[0], c.hist[1], c.hist[2]);
    c.tag -= 32;
    c.hist[2] <<= 3;
    c.hist[1] |= 8;
    printf("%c %d %d\n", c.tag, c.hist[2], c.hist[1]);
    struct Counter arr[2] = {{0}, {0}};
    struct Counter *q = arr;
    (q++)->count = 5;
    q->count = 6;
    printf("%d %d\n", arr[0].count, arr[1].count);
    return 0;
}

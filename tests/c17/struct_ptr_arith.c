#include <stdio.h>
struct Rec { int id; char tag; double val; };
int main(void) {
    struct Rec recs[4] = {{1, 'a', 1.5}, {2, 'b', 2.5}, {3, 'c', 3.5}, {4, 'd', 4.5}};
    struct Rec *p = recs;
    struct Rec *end = recs + 4;
    double total = 0;
    while (p < end) total += (p++)->val;
    printf("%.1f %d\n", total, (int)(end - recs));
    p = &recs[2];
    printf("%c %d\n", (p - 1)->tag, (p + 1)->id);
    int *idp = &recs[3].id;
    printf("%d\n", *idp);
    double *vp = &(recs + 1)->val;
    *vp *= 2;
    printf("%.1f\n", recs[1].val);
    struct Rec tmp = *p;
    *p = recs[0];
    recs[0] = tmp;
    printf("%d %d\n", recs[0].id, recs[2].id);
    struct Rec **pp = &p;
    (*pp)->tag = 'Z';
    printf("%c\n", recs[2].tag);
    return 0;
}

#include <stdio.h>
int data[5] = {1, 2, 3, 4, 5};
int *mid = &data[2];
int *end = data + 5;
char text[] = "global text";
char *tail = text + 7;
struct Link { int v; struct Link *next; };
struct Link l3 = {3, NULL};
struct Link l2 = {2, &l3};
struct Link l1 = {1, &l2};
const char *labels[] = {"zero", "one", "two"};
const char **plabel = &labels[1];
int main(void) {
    printf("%d %d\n", *mid, (int)(end - mid));
    printf("%s\n", tail);
    for (struct Link *p = &l1; p; p = p->next) printf("%d ", p->v);
    printf("\n%s %s\n", *plabel, plabel[1]);
    *mid = 30;
    printf("%d\n", data[2]);
    return 0;
}

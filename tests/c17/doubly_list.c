#include <stdio.h>
#include <stdlib.h>
typedef struct DNode { int v; struct DNode *prev, *next; } DNode;
typedef struct { DNode *head, *tail; int size; } DList;
void push_back(DList *l, int v) {
    DNode *n = malloc(sizeof(DNode));
    n->v = v; n->next = NULL; n->prev = l->tail;
    if (l->tail) l->tail->next = n; else l->head = n;
    l->tail = n; l->size++;
}
int pop_front(DList *l) {
    DNode *n = l->head; int v = n->v;
    l->head = n->next;
    if (l->head) l->head->prev = NULL; else l->tail = NULL;
    free(n); l->size--; return v;
}
int main(void) {
    DList l = {NULL, NULL, 0};
    for (int i = 1; i <= 6; i++) push_back(&l, i * i);
    for (DNode *n = l.tail; n; n = n->prev) printf("%d ", n->v);
    int f1 = pop_front(&l); int f2 = pop_front(&l);
    printf("\n%d %d\n", f1, f2);
    printf("size=%d head=%d tail=%d\n", l.size, l.head->v, l.tail->v);
    while (l.size) pop_front(&l);
    printf("%d\n", l.head == NULL && l.tail == NULL);
    return 0;
}

#include <stdio.h>
#include <stdlib.h>
typedef struct Node { int val; struct Node *next; } Node;
Node *push_front(Node *h, int v) { Node *n = malloc(sizeof *n); n->val = v; n->next = h; return n; }
Node *reverse(Node *h) {
    Node *prev = NULL;
    while (h) { Node *nx = h->next; h->next = prev; prev = h; h = nx; }
    return prev;
}
void print(const Node *h) { for (; h; h = h->next) printf("%d -> ", h->val); printf("NULL\n"); }
Node *remove_val(Node *h, int v) {
    Node **pp = &h;
    while (*pp) {
        if ((*pp)->val == v) { Node *d = *pp; *pp = d->next; free(d); }
        else pp = &(*pp)->next;
    }
    return h;
}
int main(void) {
    Node *h = NULL;
    for (int i = 1; i <= 5; i++) h = push_front(h, i);
    print(h);
    h = reverse(h);
    print(h);
    h = remove_val(h, 3);
    print(h);
    int count = 0;
    for (Node *p = h; p; p = p->next) count++;
    printf("count=%d\n", count);
    while (h) { Node *n = h->next; free(h); h = n; }
    return 0;
}

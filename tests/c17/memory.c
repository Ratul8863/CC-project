#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct Node { int val; struct Node *next; } Node;
Node *push(Node *head, int v) { Node *n = malloc(sizeof(Node)); n->val = v; n->next = head; return n; }
int main(void) {
    Node *list = NULL;
    for (int i = 1; i <= 5; i++) list = push(list, i * i);
    int total = 0;
    for (Node *p = list; p; p = p->next) { printf("%d ", p->val); total += p->val; }
    printf("| %d\n", total);
    while (list) { Node *n = list->next; free(list); list = n; }
    int *arr = calloc(10, sizeof(int));
    arr[9] = 42;
    arr = realloc(arr, 20 * sizeof(int));
    arr[19] = 1;
    char *dup = malloc(8);
    memset(dup, 'z', 7);
    dup[7] = '\0';
    printf("%d %d %d %s\n", arr[0], arr[9], arr[19], dup);
    free(arr);
    free(dup);
    return 0;
}

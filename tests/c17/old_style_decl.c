#include <stdio.h>
int twice();
int add(int, int);
struct Node;
typedef struct Node Node;
int length(Node *n);
struct Node { int v; Node *next; };
extern int late_global;
int main() {
    printf("%d %d\n", twice(21), add(2, 3));
    Node c = {3, NULL}, b = {2, &c}, a = {1, &b};
    printf("%d\n", length(&a));
    printf("%d\n", late_global);
    return 0;
}
int twice(int x) { return 2 * x; }
int add(int a, int b) { return a + b; }
int length(Node *n) { return n ? 1 + length(n->next) : 0; }
int late_global = 77;

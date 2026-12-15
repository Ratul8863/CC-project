#include <stdio.h>
#define MAX 8
typedef struct { int data[MAX]; int top; } Stack;
typedef struct { int data[MAX]; int head, tail, size; } Queue;
void spush(Stack *s, int v) { if (s->top < MAX) s->data[s->top++] = v; }
int spop(Stack *s) { return s->top > 0 ? s->data[--s->top] : -1; }
void enq(Queue *q, int v) { if (q->size < MAX) { q->data[q->tail] = v; q->tail = (q->tail + 1) % MAX; q->size++; } }
int deq(Queue *q) { if (!q->size) return -1; int v = q->data[q->head]; q->head = (q->head + 1) % MAX; q->size--; return v; }
int balanced(const char *s) {
    Stack st = {{0}, 0};
    for (; *s; s++) {
        if (*s == '(' || *s == '[') spush(&st, *s);
        else if (*s == ')') { if (spop(&st) != '(') return 0; }
        else if (*s == ']') { if (spop(&st) != '[') return 0; }
    }
    return st.top == 0;
}
int main(void) {
    Stack s = {{0}, 0};
    for (int i = 0; i < 4; i++) spush(&s, i * 3);
    while (s.top) printf("%d ", spop(&s));
    printf("\n");
    Queue q = {{0}, 0, 0, 0};
    for (int i = 1; i <= 10; i++) enq(&q, i);
    for (int i = 0; i < 3; i++) printf("%d ", deq(&q));
    enq(&q, 100);
    while (q.size) printf("%d ", deq(&q));
    printf("\n%d %d %d\n", balanced("([()])"), balanced("(]"), balanced("(("));
    return 0;
}

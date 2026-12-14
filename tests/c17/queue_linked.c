#include <stdio.h>
#include <stdlib.h>
typedef struct QNode { int v; struct QNode *next; } QNode;
typedef struct { QNode *front, *rear; int n; } Queue;
void enqueue(Queue *q, int v) {
    QNode *nd = malloc(sizeof *nd);
    nd->v = v; nd->next = NULL;
    if (q->rear) q->rear->next = nd; else q->front = nd;
    q->rear = nd; q->n++;
}
int dequeue(Queue *q, int *out) {
    if (!q->front) return 0;
    QNode *nd = q->front; *out = nd->v;
    q->front = nd->next;
    if (!q->front) q->rear = NULL;
    free(nd); q->n--; return 1;
}
int main(void) {
    Queue q = {0};
    int dist[8], visited[8] = {0};
    int adj[8][8] = {{0}};
    int edges[][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {2, 6}};
    for (int i = 0; i < 8; i++) { adj[edges[i][0]][edges[i][1]] = adj[edges[i][1]][edges[i][0]] = 1; }
    for (int i = 0; i < 8; i++) dist[i] = -1;
    enqueue(&q, 0); visited[0] = 1; dist[0] = 0;
    int u;
    while (dequeue(&q, &u))
        for (int v = 0; v < 8; v++)
            if (adj[u][v] && !visited[v]) { visited[v] = 1; dist[v] = dist[u] + 1; enqueue(&q, v); }
    for (int i = 0; i < 8; i++) printf("%d ", dist[i]);
    printf("\n%d\n", q.n);
    return 0;
}

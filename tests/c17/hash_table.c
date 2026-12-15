#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BUCKETS 7
typedef struct Entry { char key[16]; int value; struct Entry *next; } Entry;
Entry *table[BUCKETS];
unsigned hash(const char *s) { unsigned h = 5381; while (*s) h = h * 33 + (unsigned char)*s++; return h % BUCKETS; }
void put(const char *k, int v) {
    unsigned h = hash(k);
    for (Entry *e = table[h]; e; e = e->next) if (!strcmp(e->key, k)) { e->value = v; return; }
    Entry *e = malloc(sizeof *e);
    strcpy(e->key, k); e->value = v; e->next = table[h]; table[h] = e;
}
int get(const char *k, int def) { for (Entry *e = table[hash(k)]; e; e = e->next) if (!strcmp(e->key, k)) return e->value; return def; }
int main(void) {
    const char *text[] = {"the", "cat", "and", "the", "hat", "and", "the", "end"};
    for (int i = 0; i < 8; i++) put(text[i], get(text[i], 0) + 1);
    printf("%d %d %d %d\n", get("the", 0), get("and", 0), get("cat", 0), get("dog", -1));
    int total = 0;
    for (int b = 0; b < BUCKETS; b++) for (Entry *e = table[b]; e; e = e->next) total += e->value;
    printf("%d\n", total);
    return 0;
}

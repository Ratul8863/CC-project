#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct { char name[16]; int score; } Rec;
static Rec table[3] = {{"ann", 50}, {"bo", 80}, {"cy", 65}};
Rec *find(const char *n) { for (int i = 0; i < 3; i++) if (!strcmp(table[i].name, n)) return &table[i]; return NULL; }
Rec *best(void) { Rec *b = &table[0]; for (int i = 1; i < 3; i++) if (table[i].score > b->score) b = table + i; return b; }
int *make_range(int n) { int *a = malloc(n * sizeof *a); for (int i = 0; i < n; i++) a[i] = i * i; return a; }
const char *pick(int k) { static const char *names[] = {"zero", "one", "many"}; return names[k > 1 ? 2 : k]; }
char *upcase(char *s) { for (char *p = s; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32; return s; }
int main(void) {
    find("cy")->score += 30;
    printf("%s %d\n", best()->name, best()->score);
    printf("%d\n", find("zed") == NULL);
    int *r = make_range(6);
    printf("%d %d\n", r[5], *(r + 3));
    free(r);
    printf("%s %s %s\n", pick(0), pick(1), pick(9));
    char buf[] = "shout";
    printf("%s %c\n", upcase(buf), *upcase(buf));
    return 0;
}

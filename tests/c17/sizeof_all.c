#include <stdio.h>
#include <stdbool.h>
struct S { char c; int i; double d; };
struct T { char a; char b; short s; };
union U { char c; double d; int i[3]; };
int main(void) {
    printf("%d %d %d %d %d\n", (int)sizeof(char), (int)sizeof(short), (int)sizeof(int), (int)sizeof(long long), (int)sizeof(bool));
    printf("%d %d %d\n", (int)sizeof(float), (int)sizeof(double), (int)sizeof(void *));
    printf("%d %d %d\n", (int)sizeof(struct S), (int)sizeof(struct T), (int)sizeof(union U));
    int a[12];
    printf("%d %d\n", (int)sizeof a, (int)sizeof(a) / (int)sizeof a[0]);
    char *p = "abc";
    printf("%d %d\n", (int)sizeof p, (int)sizeof("abc"));
    printf("%d %d\n", (int)sizeof(1 + 1.0), (int)sizeof('x'));
    int x = 5;
    printf("%d %d\n", (int)sizeof(x++), x);
    return 0;
}

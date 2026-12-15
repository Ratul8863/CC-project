#include <stdio.h>
#include <stddef.h>
struct A { char c; double d; };
struct B { char c1; int i; char c2; };
struct C { int a[3]; char name[5]; };
int main(void) {
    struct A a; struct B b; struct C c;
    printf("%d %d %d\n", (int)sizeof a, (int)sizeof b, (int)sizeof c);
    printf("%d %d\n", (int)offsetof(struct B, i), (int)offsetof(struct B, c2));
    printf("%d %d\n", (int)sizeof c.a, (int)sizeof(c.name[0]));
    int arr[2][5];
    printf("%d %d %d\n", (int)sizeof arr, (int)sizeof arr[1], (int)sizeof **arr);
    printf("%d\n", (int)sizeof(struct A[3]));
    short s; long long l;
    printf("%d %d\n", (int)sizeof(s + s), (int)sizeof(l + s));
    printf("%d\n", (int)sizeof(char) + (int)sizeof(unsigned char) + (int)sizeof(_Bool));
    (void)a; (void)b;
    return 0;
}

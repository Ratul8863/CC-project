#include <stdio.h>
#include <string.h>
enum Kind { K_INT, K_DBL, K_STR };
struct Value {
    enum Kind kind;
    union { int i; double d; char s[12]; } as;
};
struct Value mk_int(int i) { struct Value v; v.kind = K_INT; v.as.i = i; return v; }
struct Value mk_dbl(double d) { struct Value v; v.kind = K_DBL; v.as.d = d; return v; }
struct Value mk_str(const char *s) { struct Value v; v.kind = K_STR; strncpy(v.as.s, s, 11); v.as.s[11] = 0; return v; }
void show(struct Value v) {
    switch (v.kind) {
    case K_INT: printf("int %d\n", v.as.i); break;
    case K_DBL: printf("dbl %.3f\n", v.as.d); break;
    case K_STR: printf("str %s\n", v.as.s); break;
    }
}
int main(void) {
    struct Value vals[3];
    vals[0] = mk_int(42);
    vals[1] = mk_dbl(2.5);
    vals[2] = mk_str("a long string here");
    for (int i = 0; i < 3; i++) show(vals[i]);
    struct Value *p = &vals[1];
    *p = vals[0];
    show(vals[1]);
    printf("%d\n", (int)sizeof(struct Value));
    return 0;
}

#include <stdio.h>
#include <string.h>
typedef double (*unary)(double);
double neg(double x) { return -x; }
double sq(double x) { return x * x; }
double half(double x) { return x / 2; }
struct Cmd { const char *name; unary fn; };
struct Cmd table[] = {{"neg", neg}, {"sq", sq}, {"half", half}};
unary lookup(const char *name) {
    for (int i = 0; i < 3; i++) if (strcmp(table[i].name, name) == 0) return table[i].fn;
    return NULL;
}
double compose(unary f, unary g, double x) { return f(g(x)); }
int (*pick(int which))(int, int);
int addi(int a, int b) { return a + b; }
int maxi(int a, int b) { return a > b ? a : b; }
int (*pick(int which))(int, int) { return which ? maxi : addi; }
int main(void) {
    printf("%.2f\n", lookup("sq")(3));
    printf("%.2f\n", compose(half, sq, 5));
    printf("%d\n", lookup("cube") == NULL);
    printf("%d %d\n", pick(0)(3, 4), pick(1)(3, 4));
    unary chain[] = {sq, neg, half};
    double v = 4;
    for (int i = 0; i < 3; i++) v = chain[i](v);
    printf("%.2f\n", v);
    struct Cmd *c = &table[1];
    printf("%s %.1f\n", c->name, c->fn(1.5));
    return 0;
}

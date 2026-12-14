#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
double st[64]; int sp = 0;
void push(double v) { st[sp++] = v; }
double pop(void) { return st[--sp]; }
int main(void) {
    char tok[32];
    while (scanf("%31s", tok) == 1) {
        if (isdigit((unsigned char)tok[0]) || (tok[0] == '-' && tok[1])) push(atof(tok));
        else {
            double b = pop(), a = pop();
            switch (tok[0]) {
            case '+': push(a + b); break;
            case '-': push(a - b); break;
            case '*': push(a * b); break;
            case '/': push(a / b); break;
            }
        }
    }
    printf("%.3f (depth %d)\n", st[0], sp);
    return 0;
}

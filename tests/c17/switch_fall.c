#include <stdio.h>
int days(int month, int leap) {
    switch (month) {
    case 2: return leap ? 29 : 28;
    case 4: case 6: case 9: case 11: return 30;
    default: return 31;
    }
}
int main(void) {
    for (int m = 1; m <= 12; m++) printf("%d ", days(m, 0));
    printf("\n%d\n", days(2, 1));
    int x = 2, out = 0;
    switch (x) {
    case 1: out += 1;
    case 2: out += 2;
    case 3: out += 3;
    case 4: out += 4; break;
    case 5: out += 100;
    }
    printf("%d\n", out);
    char op = '*';
    int a = 6, b = 3;
    switch (op) { case '+': printf("%d\n", a + b); break; case '*': printf("%d\n", a * b); break; }
    switch (7) { default: puts("default only"); }
    int grade = 85;
    switch (grade / 10) { case 10: case 9: puts("A"); break; case 8: puts("B"); break; default: puts("C"); }
    return 0;
}

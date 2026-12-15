#include <stdio.h>
static const int days_in[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
static const char *const month_names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
char board[3][4] = {"x.o", ".x.", "o.x"};
struct Op { char sym; int prec; } ops[] = {{'+', 1}, {'-', 1}, {'*', 2}, {'/', 2}};
int big[1000];
double weights[] = {0.1, 0.2, 0.3, 0.4};
int *ptr_to_big = big + 10;
const char *first_month = "Jan";
int main(void) {
    int doy = 0;
    for (int m = 0; m < 2; m++) doy += days_in[m];
    printf("%s %d\n", month_names[2], doy + 15);
    for (int i = 0; i < 3; i++) printf("%s\n", board[i]);
    for (int i = 0; i < 4; i++) printf("%c%d ", ops[i].sym, ops[i].prec);
    printf("\n");
    big[999] = 5; *ptr_to_big = 7;
    int s = 0; for (int i = 0; i < 1000; i++) s += big[i];
    double w = 0; for (int i = 0; i < 4; i++) w += weights[i];
    printf("%d %.1f %s\n", s, w, first_month);
    return 0;
}

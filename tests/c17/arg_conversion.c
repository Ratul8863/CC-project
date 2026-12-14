#include <stdio.h>
double half(double x) { return x / 2; }
int trunc_char(char c) { return c; }
float avg(float a[], int n) { float s = 0; for (int i = 0; i < n; i++) s += a[i]; return s / n; }
char grade(int score) { return score >= 50 ? 'P' : 'F'; }
unsigned char low(unsigned v) { return v; }
short neg_short(void) { return -5; }
long long widen(int x) { return x; }
int main(void) {
    printf("%.2f %.2f\n", half(3), half('a'));
    printf("%d %d\n", trunc_char(300), trunc_char(-129));
    float fs[] = {1.5f, 2.5f, 3.0f};
    printf("%.3f\n", avg(fs, 3));
    printf("%c%c\n", grade(70), grade(20));
    printf("%d %d %lld\n", low(0x1234), neg_short(), widen(-7));
    float r = half(5);
    printf("%.2f\n", r);
    return 0;
}

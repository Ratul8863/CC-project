#include <stdio.h>
int roman(const char *s) {
    static const int val[26] = {['I' - 'A'] = 1, ['V' - 'A'] = 5, ['X' - 'A'] = 10, ['L' - 'A'] = 50, ['C' - 'A'] = 100, ['D' - 'A'] = 500, ['M' - 'A'] = 1000};
    int total = 0;
    for (int i = 0; s[i]; i++) {
        int v = val[s[i] - 'A'], nx = s[i + 1] ? val[s[i + 1] - 'A'] : 0;
        total += v < nx ? -v : v;
    }
    return total;
}
void to_roman(int n, char *out) {
    const int vals[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
    const char *syms[] = {"M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I"};
    *out = 0;
    char *p = out;
    for (int i = 0; i < 13; i++) while (n >= vals[i]) { for (const char *q = syms[i]; *q; q++) *p++ = *q; n -= vals[i]; }
    *p = 0;
}
int main(void) {
    printf("%d %d %d\n", roman("MCMXCIV"), roman("XLII"), roman("MMXXVI"));
    char buf[32];
    to_roman(3888, buf);
    printf("%s\n", buf);
    to_roman(2026, buf);
    printf("%s\n", buf);
    return 0;
}

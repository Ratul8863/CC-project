#include <stdio.h>
enum Perm { READ = 1 << 0, WRITE = 1 << 1, EXEC = 1 << 2, ALL = READ | WRITE | EXEC };
void show(unsigned p) { printf("%c%c%c\n", p & READ ? 'r' : '-', p & WRITE ? 'w' : '-', p & EXEC ? 'x' : '-'); }
int main(void) {
    unsigned p = READ | EXEC;
    show(p);
    p |= WRITE; show(p);
    p &= ~READ; show(p);
    p ^= ALL; show(p);
    printf("%d %d\n", ALL, (p & (WRITE | EXEC)) == 0);
    unsigned octal = 0755;
    for (int shift = 6; shift >= 0; shift -= 3) show((octal >> shift) & 7);
    return 0;
}

#include <stdio.h>
char b[3][3];
char winner(void) {
    for (int i = 0; i < 3; i++) {
        if (b[i][0] != '.' && b[i][0] == b[i][1] && b[i][1] == b[i][2]) return b[i][0];
        if (b[0][i] != '.' && b[0][i] == b[1][i] && b[1][i] == b[2][i]) return b[0][i];
    }
    if (b[1][1] != '.' && ((b[0][0] == b[1][1] && b[1][1] == b[2][2]) || (b[0][2] == b[1][1] && b[1][1] == b[2][0]))) return b[1][1];
    return 0;
}
void show(void) { for (int i = 0; i < 3; i++) printf("%c %c %c\n", b[i][0], b[i][1], b[i][2]); }
int main(void) {
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) b[i][j] = '.';
    int r, c, turn = 0;
    while (scanf("%d %d", &r, &c) == 2) {
        if (r < 0 || r > 2 || c < 0 || c > 2 || b[r][c] != '.') { printf("bad move %d %d\n", r, c); continue; }
        b[r][c] = turn % 2 ? 'O' : 'X';
        turn++;
        char w = winner();
        if (w) { show(); printf("%c wins after %d moves\n", w, turn); return 0; }
    }
    show();
    printf("draw\n");
    return 1;
}

#include <stdio.h>
#include <string.h>
int main(void) {
    char cmd[16];
    int stack[16], sp = 0;
    while (scanf("%15s", cmd) == 1) {
        if (strcmp(cmd, "push") == 0) { int v; scanf("%d", &v); stack[sp++] = v; }
        else if (strcmp(cmd, "pop") == 0) { if (sp) printf("pop %d\n", stack[--sp]); else printf("empty\n"); }
        else if (strcmp(cmd, "peek") == 0) printf("peek %d\n", sp ? stack[sp - 1] : -1);
        else if (strcmp(cmd, "size") == 0) printf("size %d\n", sp);
        else if (strcmp(cmd, "quit") == 0) break;
        else printf("unknown '%s'\n", cmd);
    }
    printf("final size %d\n", sp);
    return 0;
}

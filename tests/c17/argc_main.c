#include <stdio.h>
int main(int argc, char *argv[]) {
    printf("argc=%d\n", argc);
    printf("argv0 set: %d\n", argv[0] != NULL);
    printf("argv end: %d\n", argv[argc] == NULL);
    return 0;
}

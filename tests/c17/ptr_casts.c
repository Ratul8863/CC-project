#include <stdio.h>
#include <stdint.h>
#include <string.h>
int main(void) {
    int x = 0x01020304;
    unsigned char *b = (unsigned char *)&x;
    printf("%d\n", b[0] == 4 || b[0] == 1);
    int arr[3] = {10, 20, 30};
    uintptr_t addr = (uintptr_t)&arr[0];
    int *back = (int *)(addr + sizeof(int));
    printf("%d\n", *back);
    char *cp = (char *)arr;
    int *ip = (int *)(cp + 2 * sizeof(int));
    printf("%d\n", *ip);
    float f = 1.0f;
    unsigned bits;
    memcpy(&bits, &f, sizeof bits);
    printf("%08x\n", bits);
    void (*fp)(void) = NULL;
    printf("%d\n", fp == NULL);
    const char *msg = "abc";
    char *mut = (char *)msg;
    printf("%c\n", mut[1]);
    double d = 2.5;
    long long asint = *(long long *)&d;
    printf("%llx\n", (unsigned long long)asint);
    return 0;
}

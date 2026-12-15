#include <stdio.h>
enum Shape { CIRCLE, SQUARE = 5, TRIANGLE };
typedef enum { RED, GREEN, BLUE } Color;
union Value { int i; float f; unsigned char bytes[4]; };
const char *name(Color c) {
    switch (c) {
    case RED: return "red";
    case GREEN: return "green";
    case BLUE: return "blue";
    }
    return "?";
}
int main(void) {
    printf("%d %d %d\n", CIRCLE, SQUARE, TRIANGLE);
    for (Color c = RED; c <= BLUE; c++) printf("%s ", name(c));
    printf("\n");
    union Value v;
    v.i = 0x41424344;
    printf("%c%c%c%c %d\n", v.bytes[0], v.bytes[1], v.bytes[2], v.bytes[3], (int)sizeof(union Value));
    v.f = 1.0f;
    printf("%x\n", v.i);
    enum Shape s = TRIANGLE;
    switch (s) {
    case CIRCLE: puts("circle"); break;
    case SQUARE: puts("square"); break;
    default: printf("other %d\n", s);
    }
    return 0;
}

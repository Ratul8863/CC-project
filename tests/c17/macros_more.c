#include <stdio.h>
#define SQUARE(x) ((x) * (x))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define STR(x) #x
#define XSTR(x) STR(x)
#define CAT(a, b) a##b
#define PI 3.14159
#define AREA(r) (PI * SQUARE(r))
#define DEBUG 1
#define LOG(fmt, ...) printf("[log] " fmt "\n", __VA_ARGS__)
#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))
int main(void) {
    int CAT(my, var) = 5;
    printf("%d %d %d\n", SQUARE(4), SQUARE(myvar + 1), MAX(3, 9));
    printf("%s %s\n", STR(hello world), XSTR(PI));
    printf("%.2f\n", AREA(2));
#if DEBUG
    LOG("x=%d y=%d", 1, 2);
#else
    puts("no debug");
#endif
#ifdef UNDEFINED_THING
    puts("bad");
#elif defined(DEBUG) && DEBUG > 0
    puts("elif taken");
#endif
#undef DEBUG
#ifndef DEBUG
    puts("undef ok");
#endif
    int arr[7];
    printf("%d\n", (int)ARRAY_LEN(arr));
    printf("%d\n", __LINE__);
    return 0;
}

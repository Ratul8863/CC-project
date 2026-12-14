#include <stdio.h>
void my_strcpy(char *d, const char *s) { while ((*d++ = *s++)); }
int my_strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
void my_memset(void *p, int v, int n) { unsigned char *b = p; while (n--) *b++ = (unsigned char)v; }
int main(void) {
    char buf[32];
    my_strcpy(buf, "copied!");
    printf("%s\n", buf);
    printf("%d %d %d\n", my_strcmp("abc", "abc"), my_strcmp("abd", "abc") > 0, my_strcmp("ab", "abc") < 0);
    int arr[4];
    my_memset(arr, 0, sizeof arr);
    printf("%d %d\n", arr[0], arr[3]);
    double src[3] = {1.5, 2.5, 3.5}, dst[3];
    double *p = dst; const double *q = src;
    for (int k = 0; k < 3; k++) *p++ = *q++ * 2;
    printf("%.1f %.1f %.1f\n", dst[0], dst[1], dst[2]);
    int n[] = {1, 2, 3};
    int *ip = n;
    int first = *ip++;
    int second = (*ip)++;
    int third = ++*ip;
    printf("%d %d %d | %d %d %d\n", first, second, third, n[0], n[1], n[2]);
    return 0;
}

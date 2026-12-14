#include <stdio.h>
#include <stdlib.h>
int process(int n) {
    int rc = -1;
    int *a = malloc(n * sizeof(int));
    if (!a) goto out;
    int *b = malloc(n * sizeof(int));
    if (!b) goto free_a;
    for (int i = 0; i < n; i++) { a[i] = i; b[i] = a[i] * 2; }
    rc = b[n - 1];
    free(b);
free_a:
    free(a);
out:
    return rc;
}
int main(void) {
    printf("%d\n", process(10));
    int i = 0;
again:
    if (i < 3) { printf("i=%d\n", i); i++; goto again; }
    return 0;
}

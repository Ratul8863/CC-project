#include <stdio.h>
void selection(int *a, int n) {
    for (int i = 0; i < n; i++) {
        int m = i;
        for (int j = i + 1; j < n; j++) if (a[j] < a[m]) m = j;
        int t = a[i]; a[i] = a[m]; a[m] = t;
    }
}
void insertion(int *a, int n) {
    for (int i = 1; i < n; i++) {
        int key = a[i], j = i - 1;
        while (j >= 0 && a[j] > key) { a[j + 1] = a[j]; j--; }
        a[j + 1] = key;
    }
}
void show(const int *a, int n) { for (int i = 0; i < n; i++) printf("%d%s", a[i], i + 1 < n ? "," : "\n"); }
int main(void) {
    int a[] = {5, 2, 9, 1, 5, 6}, b[] = {3, -1, 0, 8, 2};
    selection(a, 6); insertion(b, 5);
    show(a, 6); show(b, 5);
    return 0;
}

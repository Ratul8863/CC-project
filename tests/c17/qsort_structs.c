#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { char name[12]; int age; double gpa; } Student;
int by_age(const void *a, const void *b) { const Student *x = a, *y = b; return x->age - y->age; }
int by_name(const void *a, const void *b) { return strcmp(((const Student *)a)->name, ((const Student *)b)->name); }
int by_gpa_desc(const void *a, const void *b) {
    double d = ((const Student *)b)->gpa - ((const Student *)a)->gpa;
    return (d > 0) - (d < 0);
}
int cmp_int(const void *a, const void *b) { int x = *(const int *)a, y = *(const int *)b; return (x > y) - (x < y); }
void show(Student *s, int n) { for (int i = 0; i < n; i++) printf("%s:%d:%.1f ", s[i].name, s[i].age, s[i].gpa); printf("\n"); }
int main(void) {
    Student s[] = {{"Zed", 22, 3.1}, {"Amy", 19, 3.9}, {"Kim", 21, 2.8}, {"Bob", 20, 3.5}};
    int n = sizeof s / sizeof s[0];
    qsort(s, n, sizeof(Student), by_age); show(s, n);
    qsort(s, n, sizeof(Student), by_name); show(s, n);
    qsort(s, n, sizeof *s, by_gpa_desc); show(s, n);
    int keys[] = {9, 2, 7, 4, 5};
    qsort(keys, 5, sizeof(int), cmp_int);
    int want = 7;
    int *hit = bsearch(&want, keys, 5, sizeof(int), cmp_int);
    printf("%d %d\n", hit ? (int)(hit - keys) : -1, *hit);
    return 0;
}

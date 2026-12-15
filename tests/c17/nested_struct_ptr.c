#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct Employee { char name[16]; double salary; struct Employee *manager; } Employee;
void raise_all(Employee *e, int n, double pct) { for (int i = 0; i < n; i++) e[i].salary *= 1 + pct / 100; }
int main(void) {
    Employee *staff = malloc(3 * sizeof(Employee));
    strcpy(staff[0].name, "Boss"); staff[0].salary = 1000; staff[0].manager = NULL;
    strcpy(staff[1].name, "Ana"); staff[1].salary = 500; staff[1].manager = &staff[0];
    strcpy(staff[2].name, "Raj"); staff[2].salary = 400; staff[2].manager = staff + 1;
    raise_all(staff, 3, 10);
    for (Employee *e = staff; e < staff + 3; e++)
        printf("%s %.2f %s\n", e->name, e->salary, e->manager ? e->manager->name : "-");
    printf("%s\n", staff[2].manager->manager->name);
    free(staff);
    return 0;
}

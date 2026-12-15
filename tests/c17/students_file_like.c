#include <stdio.h>
#include <string.h>
#define MAXS 10
struct Student { char name[20]; int marks[3]; int total; };
int main(void) {
    struct Student s[MAXS];
    int n = 0;
    while (n < MAXS && scanf("%19s %d %d %d", s[n].name, &s[n].marks[0], &s[n].marks[1], &s[n].marks[2]) == 4) {
        s[n].total = s[n].marks[0] + s[n].marks[1] + s[n].marks[2];
        n++;
    }
    for (int i = 0; i < n - 1; i++)
        for (int j = 0; j < n - 1 - i; j++)
            if (s[j].total < s[j + 1].total || (s[j].total == s[j + 1].total && strcmp(s[j].name, s[j + 1].name) > 0)) {
                struct Student t = s[j]; s[j] = s[j + 1]; s[j + 1] = t;
            }
    printf("%-4s %-10s %5s\n", "Rank", "Name", "Total");
    for (int i = 0; i < n; i++) printf("%-4d %-10s %5d\n", i + 1, s[i].name, s[i].total);
    double avg = 0;
    for (int i = 0; i < n; i++) avg += s[i].total;
    printf("class average: %.2f\n", n ? avg / n : 0.0);
    return 0;
}

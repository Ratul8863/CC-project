#include <stdio.h>
#include <string.h>
struct Date { int d, m, y; };
struct Student { char name[20]; int roll; struct Date dob; float marks[3]; };
float avg(const struct Student *s) { return (s->marks[0] + s->marks[1] + s->marks[2]) / 3; }
int main(void) {
    struct Student s[3] = {
        {"Asha", 1, {12, 5, 2003}, {80, 90, 70}},
        {"Bilal", 2, {1, 1, 2004}, {60, 65, 70}},
        {"Chen", 3, {30, 12, 2002}, {95, 85, 99}},
    };
    int best = 0;
    for (int i = 0; i < 3; i++) {
        printf("%-6s %d %02d/%02d/%d %.2f\n", s[i].name, s[i].roll, s[i].dob.d, s[i].dob.m, s[i].dob.y, avg(&s[i]));
        if (avg(&s[i]) > avg(&s[best])) best = i;
    }
    printf("best=%s\n", s[best].name);
    struct Student copy = s[1];
    strcpy(copy.name, "Copy");
    copy.dob.y = 1999;
    printf("%s %d / %s %d\n", copy.name, copy.dob.y, s[1].name, s[1].dob.y);
    struct Student *p = &s[2];
    p->marks[0] = 0;
    printf("%.1f %d\n", s[2].marks[0], (*p).roll);
    return 0;
}

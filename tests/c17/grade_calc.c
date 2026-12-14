#include <stdio.h>
char grade(double avg) {
    if (avg >= 90) return 'A';
    else if (avg >= 80) return 'B';
    else if (avg >= 70) return 'C';
    else if (avg >= 60) return 'D';
    return 'F';
}
int main(void) {
    int n;
    scanf("%d", &n);
    for (int i = 0; i < n; i++) {
        char name[20]; int a, b, c;
        scanf("%19s %d %d %d", name, &a, &b, &c);
        double avg = (a + b + c) / 3.0;
        printf("%-8s %6.2f %c\n", name, avg, grade(avg));
    }
    return 0;
}

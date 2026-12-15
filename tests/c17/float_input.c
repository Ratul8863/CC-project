#include <stdio.h>
#include <math.h>
int main(void) {
    double a, b, c;
    scanf("%lf %lf %lf", &a, &b, &c);
    double disc = b * b - 4 * a * c;
    if (disc > 0) printf("roots %.3f %.3f\n", (-b + sqrt(disc)) / (2 * a), (-b - sqrt(disc)) / (2 * a));
    else if (disc == 0) printf("root %.3f\n", -b / (2 * a));
    else printf("complex %.3f+%.3fi\n", -b / (2 * a), sqrt(-disc) / (2 * a));
    float f;
    scanf("%f", &f);
    printf("%.2f %d\n", f, (int)f);
    return 0;
}

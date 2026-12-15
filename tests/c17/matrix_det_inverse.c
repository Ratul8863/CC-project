#include <stdio.h>
#include <math.h>
double det(double m[3][3]) {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}
void gauss(double a[3][4], double x[3]) {
    for (int c = 0; c < 3; c++) {
        int piv = c;
        for (int r = c + 1; r < 3; r++) if (fabs(a[r][c]) > fabs(a[piv][c])) piv = r;
        for (int k = 0; k < 4; k++) { double t = a[c][k]; a[c][k] = a[piv][k]; a[piv][k] = t; }
        for (int r = 0; r < 3; r++) if (r != c) {
            double f = a[r][c] / a[c][c];
            for (int k = c; k < 4; k++) a[r][k] -= f * a[c][k];
        }
    }
    for (int i = 0; i < 3; i++) x[i] = a[i][3] / a[i][i];
}
int main(void) {
    double m[3][3] = {{2, -1, 0}, {-1, 2, -1}, {0, -1, 2}};
    printf("%.3f\n", det(m));
    double a[3][4] = {{2, 1, -1, 8}, {-3, -1, 2, -11}, {-2, 1, 2, -3}};
    double x[3];
    gauss(a, x);
    printf("%.3f %.3f %.3f\n", x[0], x[1], x[2]);
    return 0;
}

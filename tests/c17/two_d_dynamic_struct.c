#include <stdio.h>
#include <stdlib.h>
typedef struct { int rows, cols; double *data; } Matrix;
Matrix mat_new(int r, int c) { Matrix m = {r, c, calloc((size_t)r * c, sizeof(double))}; return m; }
double *at(Matrix *m, int i, int j) { return &m->data[i * m->cols + j]; }
Matrix mat_mul(Matrix a, Matrix b) {
    Matrix c = mat_new(a.rows, b.cols);
    for (int i = 0; i < a.rows; i++)
        for (int j = 0; j < b.cols; j++)
            for (int k = 0; k < a.cols; k++) *at(&c, i, j) += a.data[i * a.cols + k] * b.data[k * b.cols + j];
    return c;
}
int main(void) {
    Matrix a = mat_new(2, 3), b = mat_new(3, 2);
    for (int i = 0; i < 6; i++) { a.data[i] = i + 1; b.data[i] = 6 - i; }
    Matrix c = mat_mul(a, b);
    for (int i = 0; i < c.rows; i++) { for (int j = 0; j < c.cols; j++) printf("%6.1f", *at(&c, i, j)); printf("\n"); }
    free(a.data); free(b.data); free(c.data);
    return 0;
}

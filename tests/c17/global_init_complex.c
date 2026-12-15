#include <stdio.h>
struct Item { const char *name; int qty; double price; };
struct Item inventory[] = {
    {"pen", 10, 1.25},
    {"book", 2, 12.5},
    {"bag", 1, 30.0},
};
int primes[10] = {2, 3, 5, 7};
const char *msg = "global " "string";
char letters[] = "xyz";
int *pfirst = &primes[0];
int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
static double half = 1.0 / 2;
int main(void) {
    double total = 0;
    int n = sizeof inventory / sizeof inventory[0];
    for (int i = 0; i < n; i++) total += inventory[i].qty * inventory[i].price;
    printf("%d %.2f\n", n, total);
    printf("%d %d %d\n", primes[3], primes[9], *pfirst);
    printf("%s %s %d\n", msg, letters, (int)sizeof letters);
    printf("%d %.2f\n", matrix[1][2], half);
    return 0;
}

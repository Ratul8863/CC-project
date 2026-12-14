#include <stdio.h>
int main(void) {
    for (int i = 1; i <= 15; i++) {
        printf("%s", i % 15 == 0 ? "FizzBuzz" : i % 3 == 0 ? "Fizz" : i % 5 == 0 ? "Buzz" : "");
        if (i % 3 && i % 5) printf("%d", i);
        printf(i < 15 ? " " : "\n");
    }
    int total = 0;
    for (int i = 0, j = 10; i < j; i += 2, j--) total += i * j;
    printf("%d\n", total);
    return 0;
}

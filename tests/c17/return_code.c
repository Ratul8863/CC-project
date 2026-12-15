#include <stdio.h>
int main(void) {
    int status = 0;
    for (int i = 0; i < 5; i++) status += i;
    printf("returning %d\n", status);
    return status;
}

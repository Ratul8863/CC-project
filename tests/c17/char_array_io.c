#include <stdio.h>
#include <string.h>
int main(void) {
    char name[50];
    int age;
    printf("Enter name: ");
    scanf("%49s", name);
    printf("Enter age: ");
    scanf("%d", &age);
    printf("\nHello %s, next year you will be %d.\n", name, age + 1);
    int len = strlen(name);
    printf("Your name has %d letters, first '%c', last '%c'.\n", len, name[0], name[len - 1]);
    return 0;
}

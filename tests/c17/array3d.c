#include <stdio.h>
int main(void) {
    int cube[2][3][4];
    int v = 0;
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 3; j++)
            for (int k = 0; k < 4; k++) cube[i][j][k] = v++;
    printf("%d %d %d\n", cube[0][0][0], cube[1][2][3], cube[1][0][2]);
    int sum = 0;
    for (int i = 0; i < 2; i++) for (int j = 0; j < 3; j++) for (int k = 0; k < 4; k++) sum += cube[i][j][k];
    printf("sum=%d sizeof=%d\n", sum, (int)sizeof cube);
    char names[3][8] = {"ann", "bob", "cy"};
    for (int i = 0; i < 3; i++) printf("%s ", names[i]);
    printf("\n");
    int (*row)[4] = cube[1];
    printf("%d\n", row[1][1]);
    return 0;
}

#include <stdio.h>
#include <string.h>
int main(void) {
    char words[5][16] = {"pear", "apple", "fig", "banana", "cherry"};
    for (int i = 0; i < 5; i++)
        for (int j = i + 1; j < 5; j++)
            if (strcmp(words[i], words[j]) > 0) {
                char tmp[16];
                strcpy(tmp, words[i]); strcpy(words[i], words[j]); strcpy(words[j], tmp);
            }
    for (int i = 0; i < 5; i++) printf("%s\n", words[i]);
    return 0;
}

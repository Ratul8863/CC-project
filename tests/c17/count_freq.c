#include <stdio.h>
#include <ctype.h>
int main(void) {
    int freq[26] = {0};
    int c;
    while ((c = getchar()) != EOF) if (isalpha(c)) freq[tolower(c) - 'a']++;
    for (int i = 0; i < 26; i++) if (freq[i]) printf("%c:%d ", 'a' + i, freq[i]);
    printf("\n");
    return 0;
}

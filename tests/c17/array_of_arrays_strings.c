#include <stdio.h>
#include <string.h>
#include <ctype.h>
int main(void) {
    char sentence[] = "the quick brown fox jumps over the lazy dog";
    char words[16][16];
    int n = 0;
    for (char *t = strtok(sentence, " "); t && n < 16; t = strtok(NULL, " ")) strcpy(words[n++], t);
    int longest = 0;
    for (int i = 1; i < n; i++) if (strlen(words[i]) > strlen(words[longest])) longest = i;
    printf("%d words, longest '%s'\n", n, words[longest]);
    for (int i = 0; i < n; i++) { words[i][0] = toupper(words[i][0]); printf("%s%s", words[i], i < n - 1 ? " " : "\n"); }
    char acronym[17] = {0};
    for (int i = 0; i < n; i++) acronym[i] = words[i][0];
    printf("%s\n", acronym);
    return 0;
}

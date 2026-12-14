#include <stdio.h>

typedef struct {
    char name[16];
    int score;
} Player;

enum Level { BEGINNER, INTERMEDIATE, EXPERT };

static enum Level level_of(const Player *p) {
    if (p->score >= 90) return EXPERT;
    if (p->score >= 50) return INTERMEDIATE;
    return BEGINNER;
}

int main(void) {
    Player team[3] = {{"Ada", 95}, {"Linus", 72}, {"Grace", 40}};
    const char *labels[] = {"beginner", "intermediate", "expert"};
    for (int i = 0; i < 3; i++) {
        printf("%-6s %3d %s\n", team[i].name, team[i].score, labels[level_of(&team[i])]);
    }
    return 0;
}

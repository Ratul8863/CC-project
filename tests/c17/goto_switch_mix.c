#include <stdio.h>
int main(void) {
    int state = 0, steps = 0;
    char trace[32];
    int t = 0;
top:
    steps++;
    switch (state) {
    case 0: trace[t++] = 'A'; state = 2; goto top;
    case 1: trace[t++] = 'B'; state = 3; break;
    case 2: trace[t++] = 'C'; state = 1; goto top;
    case 3: trace[t++] = 'D'; goto done;
    }
    goto top;
done:
    trace[t] = '\0';
    printf("%s %d\n", trace, steps);
    int n = 0;
    {
        int i = 0;
    loop:
        if (i < 5) { n += i; i++; goto loop; }
    }
    printf("%d\n", n);
    return 0;
}

#include <stdio.h>
int main(void){ int a[3] = {[2] = 1, [0] = 5}; printf("%d %d %d\n", a[0], a[1], a[2]); return 0; }

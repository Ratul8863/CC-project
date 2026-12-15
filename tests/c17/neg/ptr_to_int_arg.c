void take(int *p) { *p = 1; }
int main(void) { int x = 0; take(x); return x; }

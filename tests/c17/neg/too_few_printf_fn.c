int max3(int a, int b, int c) { return a > b ? (a > c ? a : c) : (b > c ? b : c); }
int main(void) { return max3(1, 2); }

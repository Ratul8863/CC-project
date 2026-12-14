#define A B
#define B A
#define F(x) F(x) + G(x)
#define G(x) F(x)
int main(void) { int A = 1; return F(A); }

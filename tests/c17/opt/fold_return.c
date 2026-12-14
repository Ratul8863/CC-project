/* Constant folding + store->load forwarding + algebraic x+0: main must become `ret i32 16`. */
int main(void) {
  int x = 2 * 8;
  return x + 0;
}

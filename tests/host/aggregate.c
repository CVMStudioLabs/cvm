struct pair {
  int a, b;
};
int main(void) {
  struct pair p;
  return __cvm_native(0, p);
}

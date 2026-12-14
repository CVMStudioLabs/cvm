static void swap(int *a, int *b) {
  int temp = *a;
  *a = *b;
  *b = temp;
}
int main(void) {
  int a = 3, b = 7;
  swap(&a, &b);
  return a * 10 + b;
}

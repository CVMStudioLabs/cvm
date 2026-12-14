static int update(int value) {
  int *p = &value;
  *p += 3;
  return value;
}
int main(void) {
  int a = 2;
  int b = a++;
  return update(a) * 10 + b;
}

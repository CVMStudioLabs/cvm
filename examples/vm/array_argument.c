static int sum(const int a[], int n) {
  int total = 0;
  while (n)
    total += a[--n];
  return total;
}
int main(void) {
  int values[] = {2, 4, 8};
  return sum(values, 3);
}

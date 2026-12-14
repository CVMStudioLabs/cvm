int main(void) {
  int n = 7;
  {
    int n = 3;
    ++n;
  }
  return n;
}

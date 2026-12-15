int main(void) {
  unsigned char x = 1;
  return sizeof(+x) == sizeof(int);
}

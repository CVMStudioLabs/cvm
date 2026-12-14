int main(void) {
  int count = 0;
  switch (2) {
  case 1:
    return 1;
  case 2:
    ++count;
  case 3:
    count += 3;
    break;
  default:
    return 2;
  }
  return count;
}

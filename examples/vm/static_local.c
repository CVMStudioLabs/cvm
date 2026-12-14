static int next(void) {
  static int count = 40;
  return ++count;
}
int main(void) {
  next();
  return next();
}

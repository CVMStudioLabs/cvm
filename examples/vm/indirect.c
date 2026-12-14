int twice(int a) { return a * 2; }
int (*ptr)(int) = twice;
int apply(int (*fn)(int), int x) { return fn(x); }
int main(void) { return apply(ptr, 42); }

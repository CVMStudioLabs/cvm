static unsigned char low(unsigned int n) { return n; }
int main(void) { return low(0x1234U) != 0x34; }

/* Exercise narrow stores, sign extension and zero extension. */
int main(void) {
  unsigned int i, sum = 0;
  volatile unsigned char byte;
  volatile short sample;
  for (i = 0; i < 150000; ++i) {
    byte = i;
    sample = (int)(i & 32767) - 16000;
    sum += byte + sample;
  }
  return sum;
}

int main(void) {
  unsigned int word = 0x12345678U;
  unsigned char *bytes = (unsigned char *)&word;
  return bytes[0] != 0x78 || bytes[3] != 0x12;
}

#include <stdio.h>
#include <string.h>
int main(void) {
  FILE *f = tmpfile();
  unsigned char bytes[4] = {0, 1, 2, 255};
  unsigned char copy[4];
  fpos_t pos;
  if (!f || setvbuf(f, NULL, _IOFBF, BUFSIZ)) return 1;
  if (fwrite(bytes, 2, 2, f) != 2 || ftell(f) != 4) return 2;
  if (fseek(f, -1, SEEK_END) || fgetpos(f, &pos) || fgetc(f) != 255) return 3;
  if (fgetc(f) != EOF || !feof(f)) return 4;
  if (fsetpos(f, &pos) || feof(f) || fgetc(f) != 255) return 5;
  rewind(f);
  if (fread(copy, 2, 3, f) != 2 || !feof(f) || copy[0] || copy[3] != 255) return 6;
  return fclose(f);
}

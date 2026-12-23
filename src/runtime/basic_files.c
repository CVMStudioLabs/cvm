/** @file Numbered streams, subject to the host file capability. */
#include <stdio.h>
static FILE *streams[14];
/** Check the stream number before indexing the table. */
static FILE *stream(int n) {
  if (n < 1 || n > 13)
    return NULL;
  return streams[n];
}
/** Return one when the requested slot can be opened. */
int cvm_b_open(int n, char *path, char *mode) {
  if (n < 1 || n > 13 || streams[n])
    return 0;
  streams[n] = fopen(path, mode);
  return streams[n] != NULL;
}
/** Release the slot even if the host reports a flush error. */
int cvm_b_close(int n) {
  FILE *f = stream(n);
  if (!f)
    return 0;
  streams[n] = NULL;
  return fclose(f) == 0;
}
/** Write a line and report success. */
int cvm_b_write(int n, char *s) {
  FILE *f = stream(n);
  if (!f)
    return 0;
  return fputs(s, f) >= 0 && fputc(10, f) >= 0;
}
/** Read one bounded line. */
char *cvm_b_read(int n, char *out) {
  FILE *f = stream(n);
  int c, i = 0;
  if (f)
    while ((c = fgetc(f)) != EOF && c != 10)
      if (c != 13 && i < 255)
        out[i++] = c;
  out[i] = 0;
  return out;
}
/** Query end of file or an invalid stream. */
int cvm_b_eof(int n) {
  FILE *f = stream(n);
  return !f || feof(f) || ferror(f);
}

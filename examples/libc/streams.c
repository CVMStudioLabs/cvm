#include <stdio.h>
#include <string.h>
int main(void) {
  char line[8];
  if (!fgets(line, sizeof line, stdin) || strcmp(line, "abc\n"))
    return 1;
  if (getc(stdin) != EOF || !feof(stdin) || ferror(stdin))
    return 2;
  if (ungetc('x', stdin) != 'x' || feof(stdin) || fgetc(stdin) != 'x')
    return 3;
  if (fputc('x', stdin) != EOF || !ferror(stdin))
    return 4;
  clearerr(stdin);
  if (fprintf(stderr, "error %d\n", 42) != 9 || fputs(line, stdout) == EOF)
    return 5;
  return ferror(stdin) || fflush(NULL);
}

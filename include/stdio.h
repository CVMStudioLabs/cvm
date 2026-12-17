#ifndef CVM_STDIO_H
#define CVM_STDIO_H
#include <stddef.h>
#define EOF (-1)
int putchar(int);
int getchar(void);
int puts(const char *);
#include <stdarg.h>
int printf(const char *, ...);
int sprintf(char *, const char *, ...);
int snprintf(char *, size_t, const char *, ...);
int vprintf(const char *, va_list);
int vsprintf(char *, const char *, va_list);
int vsnprintf(char *, size_t, const char *, va_list);

typedef struct {
  int handle, error, end, pushed;
} FILE;
extern FILE __cvm_in, __cvm_out, __cvm_err;
#define stdin (&__cvm_in)
#define stdout (&__cvm_out)
#define stderr (&__cvm_err)
#define BUFSIZ 1024
int fgetc(FILE *);
int getc(FILE *);
int ungetc(int, FILE *);
int fputc(int, FILE *);
int putc(int, FILE *);
char *fgets(char *, int, FILE *);
int fputs(const char *, FILE *);
size_t fread(void *, size_t, size_t, FILE *);
size_t fwrite(const void *, size_t, size_t, FILE *);
int feof(FILE *);
int ferror(FILE *);
void clearerr(FILE *);
int fflush(FILE *);
int fprintf(FILE *, const char *, ...);
int vfprintf(FILE *, const char *, va_list);
#endif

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
void perror(const char *);
void clearerr(FILE *);
int fflush(FILE *);
int fprintf(FILE *, const char *, ...);
int vfprintf(FILE *, const char *, va_list);
#define FOPEN_MAX 16
#define FILENAME_MAX 260
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define _IONBF 0
#define _IOLBF 1
#define _IOFBF 2
typedef long fpos_t;
FILE *fopen(const char *, const char *);
FILE *freopen(const char *, const char *, FILE *);
FILE *tmpfile(void);
int fclose(FILE *);
int remove(const char *);
int rename(const char *, const char *);
int fseek(FILE *, long, int);
long ftell(FILE *);
void rewind(FILE *);
int fgetpos(FILE *, fpos_t *);
int fsetpos(FILE *, const fpos_t *);
int setvbuf(FILE *, char *, int, size_t);
void setbuf(FILE *, char *);
int scanf(const char *, ...);
int sscanf(const char *, const char *, ...);
int fscanf(FILE *, const char *, ...);
int vscanf(const char *, va_list);
int vsscanf(const char *, const char *, va_list);
int vfscanf(FILE *, const char *, va_list);
#endif

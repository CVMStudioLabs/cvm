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
#endif

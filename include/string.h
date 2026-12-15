#ifndef CVM_STRING_H
#define CVM_STRING_H
#include <stddef.h>
size_t strlen(const char *);
char *strchr(const char *, int);
char *strstr(const char *, const char *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
void *memcpy(void *, const void *, size_t);
#endif

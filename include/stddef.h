#ifndef CVM_STDDEF_H
#define CVM_STDDEF_H
typedef unsigned int size_t;
typedef int ptrdiff_t;
typedef int wchar_t;
#define NULL ((void *)0)
#define offsetof __builtin_offsetof
#endif

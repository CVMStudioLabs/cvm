#ifndef CVM_STDARG_H
#define CVM_STDARG_H
typedef unsigned int *va_list;
#define va_start __cvm_va_start
#define va_arg __cvm_va_arg
#define va_end __cvm_va_end
#endif

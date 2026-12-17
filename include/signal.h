#ifndef CVM_SIGNAL_H
#define CVM_SIGNAL_H
typedef int sig_atomic_t;
typedef void (*__cvm_handler)(int);
#define SIG_DFL ((__cvm_handler)0)
#define SIG_IGN ((__cvm_handler)-2)
#define SIG_ERR ((__cvm_handler)-1)
#define SIGABRT 1
#define SIGFPE 2
#define SIGILL 3
#define SIGINT 4
#define SIGSEGV 5
#define SIGTERM 6
__cvm_handler signal(int, __cvm_handler);
int raise(int);
#endif

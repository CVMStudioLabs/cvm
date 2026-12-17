/* Re-evaluate NDEBUG each time this header is included. */
#undef assert
#ifdef NDEBUG
#define assert __cvm_ignore_assert
#else
void __cvm_assert(int);
#define assert __cvm_assert
#endif

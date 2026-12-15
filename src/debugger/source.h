#ifndef CVM_SOURCE_H
#define CVM_SOURCE_H
#include "../cvm.h"
typedef struct {
  char *file, *function;
  Word line, unit, entry;
} Location;
extern Location *locations;
int source_load(const char *path, const unsigned char *image, size_t length,
                Word count);
void source_free(void);
int source_find(const char *name, Word *pc);
void source_show(Word pc);
void source_list(Word pc);
void source_functions(void);
#endif

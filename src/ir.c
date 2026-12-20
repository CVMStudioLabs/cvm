/** @file
 * @brief Shared register IR to CVO record writer for hosted front ends.
 */
#include "cvm_ir.h"

int cvm_ir_write(FILE *stream, const Record *first, int debug) {
  const Record *r;
  for (r = first; r; r = r->next) {
    if (r->op == OMIT)
      continue;
    if (r->op == DEBUG_RECORD) {
      fprintf(stream, "G %s\n", r->label);
      continue;
    }
    if (debug && r->function)
      fprintf(stream, "G F %s\n", r->function);
    if (debug && r->op >= 0 && r->file)
      fprintf(stream, "G S %d %s\n", r->line, r->file);
    if (r->path && r->column > 0)
      fprintf(stream, "G P %d %d %s\n", r->row, r->column, r->path);
    if (r->op == LABEL)
      fprintf(stream, "L %s\n", r->label);
    else
      fprintf(stream, "I %d %lu %lu %lu %s\n", r->op, (unsigned long)r->a,
              (unsigned long)r->b, (unsigned long)r->c, r->label);
  }
  return ferror(stream) != 0;
}

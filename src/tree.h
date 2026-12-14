#include "common.h"
typedef struct Node Node;
struct Node {
  char *kind, *s;
  int line;
  /* Only scanner tokens need the original location for syntax diagnostics. */
  char *file;
  int source_line, column;
  Node *a, *b, *c, *next;
};
#define IS(n, k) ((n) != NULL && EQS((n)->kind, (k)))

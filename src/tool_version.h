/** @file
 * @brief Version query shared by hosted command line tools.
 */
#ifndef CVM_TOOL_VERSION_H
#define CVM_TOOL_VERSION_H
#include "cvm_version.h"
#include <stdio.h>
#include <string.h>

static int version_requested(int argc, char **argv) {
  if (argc != 2 || strcmp(argv[1], "--version"))
    return 0;
  puts("CVM " CVM_VERSION);
  return 1;
}
#endif

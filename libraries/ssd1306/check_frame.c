/** @file Optional Studio Run entry point, omitted from standalone images. */
#include <stdio.h>

int main(void);
extern int cvm_gfx_dirty, cvm_gfx_ready;

/** Preserve the application result and report only a successful unsent frame. */
int __cvm_check_frame(void) {
  int result = main();
  if (!result && cvm_gfx_ready && cvm_gfx_dirty)
    puts("OLED warning: unsent changes. Call gfx_show() or GFX_SHOW().");
  return result;
}

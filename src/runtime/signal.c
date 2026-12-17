/** @file
 * @brief Software signals stay inside the guest. No OS handlers are installed.
 */
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
static __cvm_handler handlers[7];

__cvm_handler signal(int number, __cvm_handler handler) {
  __cvm_handler old;
  if (number < 1 || number > 6 || handler == SIG_ERR) {
    errno = EINVAL;
    return SIG_ERR;
  }
  old = handlers[number];
  handlers[number] = handler;
  return old;
}

int raise(int number) {
  __cvm_handler handler;
  if (number < 1 || number > 6)
    return -1;
  handler = handlers[number];
  if (handler == SIG_IGN)
    return 0;
  if (handler == SIG_DFL)
    abort();
  handlers[number] = SIG_DFL;
  handler(number);
  return 0;
}

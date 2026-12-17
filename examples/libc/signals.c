#include <signal.h>
static sig_atomic_t seen;
static void handle(int number) { seen = number; }
int main(void) {
  if (signal(SIGINT, handle) != SIG_DFL || raise(SIGINT)) return 1;
  if (seen != SIGINT || signal(SIGINT, SIG_IGN) != SIG_DFL) return 2;
  seen = 0;
  return raise(SIGINT) || seen || signal(0, handle) != SIG_ERR;
}

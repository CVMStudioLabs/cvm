/** @file Check command readiness between guest slices. */
#ifndef MON_POLL_H
#define MON_POLL_H
#ifdef _WIN32
#include <conio.h>
#include <windows.h>
static int waiting(void) {
  HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
  DWORD n = 0;
  if (GetFileType(h) == FILE_TYPE_CHAR)
    return _kbhit();
  if (GetFileType(h) == FILE_TYPE_PIPE)
    return !PeekNamedPipe(h, NULL, 0, NULL, &n, NULL) || n;
  return 1;
}
#else
#include <poll.h>
static int waiting(void) {
  struct pollfd f;
  f.fd = 0;
  f.events = POLLIN;
  f.revents = 0;
  return poll(&f, 1, 0) != 0;
}
#endif
#endif

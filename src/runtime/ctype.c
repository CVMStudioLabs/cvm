/** @file
 * @brief Character classification for the guest C locale. */
#include <ctype.h>
int isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isalnum(int c) { return isalpha(c) || isdigit(c); }
int isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }
int isascii(int c) { return c >= 0 && c <= 127; }
int isblank(int c) { return c == ' ' || c == '\t'; }
int iscntrl(int c) { return (c >= 0 && c < 32) || c == 127; }
int isgraph(int c) { return c >= 33 && c <= 126; }
int islower(int c) { return c >= 'a' && c <= 'z'; }
int isprint(int c) { return c == 32 || isgraph(c); }
int ispunct(int c) { return isgraph(c) && !isalnum(c); }
int isupper(int c) { return c >= 'A' && c <= 'Z'; }
int tolower(int c) { return isupper(c) ? c + 32 : c; }
int toupper(int c) { return islower(c) ? c - 32 : c; }
int isxdigit(int c) {
  return isdigit(c) || (tolower(c) >= 'a' && tolower(c) <= 'f');
}

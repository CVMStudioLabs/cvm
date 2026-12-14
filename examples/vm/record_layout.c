#include <stddef.h>
struct Packet {
  char tag;
  unsigned int value;
  short crc;
};
int main(void) {
  return sizeof(struct Packet) != 12 || offsetof(struct Packet, value) != 4;
}

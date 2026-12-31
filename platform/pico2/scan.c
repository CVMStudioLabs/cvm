/** @file Address-only I2C discovery for the idle, single-controller Pico 2. */
#include "io.h"

/** Send START, seven address bits plus W, sample ACK and send STOP.
 * No register, control or payload byte follows the address. Line operations
 * only pull low or release. Abort on a held clock or unexpected low SDA.
 */
static int address_ack(unsigned address) {
  unsigned mask;
  int ack;
  if (!scan_clock(1) || !scan_data(1))
    return -1;
  scan_data(0);
  for (mask = 128; mask; mask >>= 1) {
    int high = ((address << 1) & mask) != 0;
    scan_clock(0);
    scan_data(high);
    if (!scan_clock(1) || (high && !scan_data(1)))
      return -1;
  }
  scan_clock(0);
  scan_data(1);
  if (!scan_clock(1))
    return -1;
  ack = !scan_data(1);
  scan_clock(0);
  scan_data(0);
  if (!scan_clock(1) || !scan_data(1))
    return -1;
  return ack;
}

/** Skip reserved addresses. Always release the pins and restore I2C0. */
int scan_bus(unsigned char found[128]) {
  unsigned address;
  int result = 0;
  scan_begin();
  for (address = 8; address < 120; address++) {
    int ack = address_ack(address);
    if (ack < 0) {
      result = -1;
      break;
    }
    found[address] = (unsigned char)ack;
  }
  scan_end();
  return result;
}

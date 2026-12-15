#include <displays/ssd1306.h>
#include <hal/i2c.h>

#define OLED 0x3c

int oled_enable(void) {
  unsigned char commands[2] = {0xa6, 0xaf};
  return i2c_status(i2c_send(OLED, 0, commands, 2));
}
int oled_page(unsigned int page, unsigned int column,
              const unsigned char *pixels, unsigned int count) {
  unsigned char position[3];
  int status;
  if (page > 7 || column > 127 || !count || count > 128 - column)
    return CVM_I2C_RANGE;
  position[0] = 0xb0 + page;
  position[1] = column & 15;
  position[2] = 0x10 + (column >> 4);
  status = i2c_status(i2c_send(OLED, 0, position, 3));
  if (status)
    return status;
  return i2c_status(i2c_send(OLED, 0x40, pixels, count));
}

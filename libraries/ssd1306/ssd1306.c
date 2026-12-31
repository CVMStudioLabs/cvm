#include <displays/ssd1306.h>
#include <hal/i2c.h>

static unsigned int panel = 0x3c;

int oled_enable(void) {
  unsigned char commands[2] = {0xa6, 0xaf};
  panel = 0x3c;
  return i2c_status(i2c_send(panel, 0, commands, 2));
}
/** Adjust segment current without changing graphics memory. */
int oled_contrast(unsigned int level) {
  unsigned char commands[2];
  if (level > 255)
    return CVM_I2C_RANGE;
  commands[0] = 0x81;
  commands[1] = level;
  return i2c_status(i2c_send(panel, 0, commands, 2));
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
  status = i2c_status(i2c_send(panel, 0, position, 3));
  if (status)
    return status;
  return i2c_status(i2c_send(panel, 0x40, pixels, count));
}

int oled_begin(unsigned int address) {
  unsigned char setup[] = {
      0xae, 0xa8, 0x3f, 0xda, 0x12, /* off, 64 lines, alternate COM pins */
      0x8d, 0x14, 0x20, 0x02,       /* internal pump, page addressing */
      0x81, 0x7f,                   /* restore normal contrast after dimming */
      0xa1, 0xc8, 0xa4, 0xa6};      /* orientation, RAM, normal pixels */
  unsigned char blank[128];
  unsigned char on = 0xaf;
  unsigned int i;
  int status;
  if (address != 0x3c && address != 0x3d)
    return CVM_I2C_RANGE;
  status = i2c_status(i2c_send(address, 0, setup, sizeof setup));
  if (status)
    return status;
  panel = address;
  for (i = 0; i < 128; i++)
    blank[i] = 0;
  for (i = 0; i < 8; i++) {
    status = oled_page(i, 0, blank, 128);
    if (status)
      return status;
  }
  return i2c_status(i2c_send(panel, 0, &on, 1));
}

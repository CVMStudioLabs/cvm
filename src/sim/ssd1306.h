/** @file
 * @brief SSD1306 page-addressed display model for a 128 by 64 panel.
 */
#ifndef CVM_SIM_SSD1306_H
#define CVM_SIM_SSD1306_H
#include "i2c.h"
typedef struct {
  CvmSimDevice device;
  unsigned char ram[8][128];
  unsigned page, column;
  int enabled, inverse, written;
  unsigned contrast; /**< Segment current setting. Pixels remain monochrome. */
} CvmSimOled;

/** Attach a panel at either supported seven-bit address (0x3c or 0x3d). */
int cvm_sim_oled_attach_at(CvmSimBus *bus, CvmSimOled *display, Word address);
int cvm_sim_oled_attach(CvmSimBus *bus, CvmSimOled *display);
/** Visible pixels account for blanking and inversion without advancing RAM. */
int cvm_sim_pixel(const CvmSimOled *display, unsigned x, unsigned y);
#endif

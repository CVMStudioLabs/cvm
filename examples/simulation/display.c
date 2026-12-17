#include <displays/ssd1306.h>
int main(void) {
  unsigned char pixels[] = {127, 8, 8, 8, 127, 0, 125};
  if (oled_begin(CVM_OLED_ADDRESS))
    return 1;
  return oled_page(3, 60, pixels, sizeof pixels);
}

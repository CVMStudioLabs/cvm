#include "hal.h"

static int transfer(void *ctx, const Word *args, Word *result) {
  const CvmSpi *spi = ((CvmHal *)ctx)->spi;
  unsigned char rx;
  if (spi->transfer(spi->context, (unsigned char)args[0], &rx))
    return -1;
  *result = rx;
  return 0;
}

void cvm_hal_spi(CvmHal *hal, const CvmSpi *spi) {
  hal->spi = spi;
  hal->services[CVM_SPI_TRANSFER].arity = 1;
  hal->services[CVM_SPI_TRANSFER].call = spi && spi->transfer ? transfer : NULL;
}

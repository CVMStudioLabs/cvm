#ifndef CVM_DEVICES_H
#define CVM_DEVICES_H
/* Shared guest/host ABI. IDs are stable across host implementations. */
#define CVM_GPIO_SET 0
#define CVM_GPIO_CLEAR 1
#define CVM_GPIO_READ 2
#define CVM_UART_WRITE 3
#define CVM_MILLIS 4
#define CVM_DELAY_MS 5
#define CVM_SPI_TRANSFER 6
#define CVM_I2C_WRITE 7
#define CVM_I2C_READ 8
#define CVM_GPIO_INPUT 0x40020010u
#define CVM_GPIO_OUTPUT 0x40020014u
#endif

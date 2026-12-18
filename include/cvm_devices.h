#ifndef CVM_DEVICES_H
#define CVM_DEVICES_H
#include "cvm_stream.h"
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
#define CVM_HAL_VERSION 9
#define CVM_HAL_AVAILABLE 10
/* 11 is reserved for console readiness. */
#define CVM_EVENT_POLL 12
#define CVM_EVENT_BYTES 16
#define CVM_GPIO_TOGGLE 13
#define CVM_GPIO_GET 14

#define CVM_I2C_RECEIVE 15
#define CVM_I2C_SEND 16
#define CVM_EXIT 18
#define CVM_TIME 19
#define CVM_FLOAT_OP 20
#define CVM_MATH_OP 21
#define CVM_DECIMAL_OP 22
#define CVM_FIXED_OP 23
#define CVM_FIXED_MATH_OP 24
#define CVM_I2C_MAX 128
#define CVM_I2C_OK 0
#define CVM_I2C_UNAVAILABLE 1
#define CVM_I2C_ABSENT 2
#define CVM_I2C_REJECTED 3
#define CVM_I2C_TIMEOUT 4
#define CVM_I2C_RANGE 5

/* Logical device IDs, independent of GPIO masks and native IDs. */
#define CVM_DEFAULT_DEVICE 0
#define CVM_LED_USER 1
#define CVM_LED_GREEN CVM_LED_USER
#define CVM_BUTTON_USER 2

#define CVM_GPIO_INPUT 0x40020010u
#define CVM_GPIO_OUTPUT 0x40020014u
#endif

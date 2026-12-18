#ifndef CVM_FIXED_OPS_H
#define CVM_FIXED_OPS_H
/* Shared guest and HAL ABI. */
#define CVM_FX_ADD 0
#define CVM_FX_SUB 1
#define CVM_FX_MUL 2
#define CVM_FX_DIV 3
#define CVM_FX_LERP 4
#define CVM_FX_RESCALE 5

#define FX_SATURATE 0
#define FX_CHECKED 1
#define FX_WRAP 2
#define FX_OVERFLOW 1
#define FX_DIVZERO 2
#define FX_DOMAIN 4
#define FX_INVALID 8
#define FX_BUFFER 16

#endif

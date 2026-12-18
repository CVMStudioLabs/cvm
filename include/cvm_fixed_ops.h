#ifndef CVM_FIXED_OPS_H
#define CVM_FIXED_OPS_H
/* Shared guest and HAL ABI. */
#define CVM_FX_ADD 0
#define CVM_FX_SUB 1
#define CVM_FX_MUL 2
#define CVM_FX_DIV 3
#define CVM_FX_LERP 4
#define CVM_FX_RESCALE 5

/* Service 24 uses its own operation namespace. */
#define CVM_FX_SIN 0
#define CVM_FX_COS 1
#define CVM_FX_TAN 2
#define CVM_FX_ATAN 3
#define CVM_FX_ATAN2 4
#define CVM_FX_EXP 5
#define CVM_FX_LOG 6
#define CVM_FX_LOG10 7
#define CVM_FX_POW 8
#define CVM_FX_SQRT 9
#define CVM_FX_HYPOT 10
#define CVM_FX_MAP 11
#define CVM_FX_MIN 12
#define CVM_FX_MAX 13
#define CVM_FX_CLAMP 14

#define FX_SATURATE 0
#define FX_CHECKED 1
#define FX_WRAP 2
#define FX_OVERFLOW 1
#define FX_DIVZERO 2
#define FX_DOMAIN 4
#define FX_INVALID 8
#define FX_BUFFER 16

#endif

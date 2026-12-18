#ifndef CVM_MATH_H
#define CVM_MATH_H
#define HUGE_VAL (1.0 / 0.0)
double acos(double x);
float acosf(float x);
double asin(double x);
float asinf(float x);
double atan(double x);
float atanf(float x);
double atan2(double x, double y);
float atan2f(float x, float y);
double cos(double x);
float cosf(float x);
double sin(double x);
float sinf(float x);
double tan(double x);
float tanf(float x);
double cosh(double x);
float coshf(float x);
double sinh(double x);
float sinhf(float x);
double tanh(double x);
float tanhf(float x);
double exp(double x);
float expf(float x);
double frexp(double x, int *exp);
float frexpf(float x, int *exp);
double ldexp(double x, int exp);
float ldexpf(float x, int exp);
double log(double x);
float logf(float x);
double log10(double x);
float log10f(float x);
double modf(double x, double *whole);
float modff(float x, float *whole);
double pow(double x, double y);
float powf(float x, float y);
double sqrt(double x);
float sqrtf(float x);
double ceil(double x);
float ceilf(float x);
double fabs(double x);
float fabsf(float x);
double floor(double x);
float floorf(float x);
double fmod(double x, double y);
float fmodf(float x, float y);
#endif

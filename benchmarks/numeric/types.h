/* Guest scalar and constants for the same calculations in each format. */
#ifdef SINGLE
typedef float Number;
#define THREE 3.0f
#define FACTOR 1.5f
#define SIX 6.0f
#define QUARTER 0.25f
#define TWO 2.0f
#define FOUR 4.0f
#define FIVE 5.0f
#define NINE 9.0f
#define OFFSET 32.0f
#define STEP 0.0625f
#define SCALE 65536.0f
#define SINE sinf
#define COSINE cosf
#define ROOT sqrtf
#define LOG logf
#else
#ifdef DOUBLE
typedef double Number;
#define THREE 3.0
#define FACTOR 1.5
#define SIX 6.0
#define QUARTER 0.25
#define TWO 2.0
#define FOUR 4.0
#define FIVE 5.0
#define NINE 9.0
#define OFFSET 32.0
#define STEP 0.0625
#define SCALE 65536.0
#define SINE sin
#define COSINE cos
#define ROOT sqrt
#define LOG log
#else
#include <fixed.h>
typedef fixed_t Number;
#define ONE 65536
#define THREE 196608
#define FACTOR 98304
#define SIX 393216
#define QUARTER 16384
#endif
#endif

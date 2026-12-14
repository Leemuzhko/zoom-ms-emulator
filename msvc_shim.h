#ifdef _MSC_VER
#include <intrin.h>
#define __attribute__(x)
static __inline int __builtin_ctz(unsigned x){unsigned long i;_BitScanForward(&i,x);return (int)i;}
static __inline int __builtin_popcount(unsigned x){return (int)__popcnt(x);}
#endif

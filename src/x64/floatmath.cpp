// The float forms of the C library's functions, as Visual C++ 6 had them: the
// double one, with its result rounded. Microsoft's x64 library has float
// versions of its own, and about one result of sinf in 700 differs in its
// last bit. That is enough to move an object, so a level played on the 64-bit
// server would slowly differ from the 32-bit one.
#include <math.h>

#pragma function(sinf, cosf, tanf, asinf, acosf, atanf, atan2f, expf, logf, log10f, powf)

extern "C" {
float __cdecl sinf(float x)            { return (float)sin((double)x); }
float __cdecl cosf(float x)            { return (float)cos((double)x); }
float __cdecl tanf(float x)            { return (float)tan((double)x); }
float __cdecl asinf(float x)           { return (float)asin((double)x); }
float __cdecl acosf(float x)           { return (float)acos((double)x); }
float __cdecl atanf(float x)           { return (float)atan((double)x); }
float __cdecl atan2f(float y, float x) { return (float)atan2((double)y, (double)x); }
float __cdecl expf(float x)            { return (float)exp((double)x); }
float __cdecl logf(float x)            { return (float)log((double)x); }
float __cdecl log10f(float x)          { return (float)log10((double)x); }
float __cdecl powf(float x, float y)   { return (float)pow((double)x, (double)y); }
}

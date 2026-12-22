/* bits/floatn.h -- glibc's, in front of it: the game's C++ is compiled for
   clang's Windows target, which has no __float128; glibc's asks only
   whether it is clang. */
#if defined(NOLF_NATIVE) && defined(_MSC_EXTENSIONS)
#ifndef _BITS_FLOATN_H
#define _BITS_FLOATN_H
#include <features.h>
#define __HAVE_FLOAT128 0
#define __HAVE_DISTINCT_FLOAT128 0
#define __HAVE_FLOAT64X 0
#define __HAVE_FLOAT64X_LONG_DOUBLE 0
#ifndef __ASSEMBLER__
#include <bits/floatn-common.h>
#endif
#endif
#else
#include_next <bits/floatn.h>
#endif

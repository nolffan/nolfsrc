// The string streams of Visual C++ 6's <strstrea.h> (see fstream.h).
#pragma once
#include "fstream.h"

using std::strstreambuf;

// The old class took a length of any integer type. The standard one has two
// constructors, and most types fit both.
class x64_istrstream : public std::istrstream
{
public:
	x64_istrstream(const char* p) : std::istrstream(p) {}
	template <class N> x64_istrstream(const char* p, N n) : std::istrstream(p, (std::streamsize)n) {}
};
#define istrstream x64_istrstream

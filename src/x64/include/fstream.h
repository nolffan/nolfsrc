// The stream classes of Visual C++ 6's <iostream.h>, <fstream.h> and
// <iomanip.h>, by their old names, on the standard ones.
#pragma once
#include <fstream>
#include <iomanip>
#include <iostream>
#include <strstream>

using std::cerr;
using std::cin;
using std::cout;
using std::dec;
using std::endl;
using std::ends;
using std::filebuf;
using std::flush;
using std::fstream;
using std::hex;
using std::ifstream;
using std::ios;
using std::iostream;
using std::istream;
using std::ofstream;
using std::ostream;
using std::ostrstream;
using std::setiosflags;
using std::streambuf;
using std::streampos;
using std::strstream;
using std::ws;

#define nocreate in   // ios::nocreate: a standard ifstream never creates a file

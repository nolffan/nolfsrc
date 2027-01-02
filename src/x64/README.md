# The 64-bit build's own files

Only `build/x64.py` compiles these. No other build sees them. See "The
64-bit build" in `docs/BUILDING.md`.

| File | What |
|---|---|
| `include/` | The headers that Visual C++ 6 had and today's compilers do not (`<fstream.h>`, `<strstrea.h>`, `"winres.h"`), written on the standard ones. |
| `floatmath.cpp` | `sinf` and its like, as Visual C++ 6 had them. |
| `test/` | `make test-x64`: a program that hosts a level, and a client that joins it and plays. |

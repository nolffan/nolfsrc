// tcpqarray.cpp -- src/engine/lithtech/tcpqarray.cpp, and the
// CMoArray<TCPQueryResponseC4> member TCPQueryArrayT::Insert2 is an alias
// of (README.md): TCPQueryResponseC4 is defined only there.
#include "../../src/engine/lithtech/tcpqarray.cpp"

// (an inline explicit specialization there: taking its address emits it)
static LTBOOL (CMoArray<TCPQueryResponseC4, DefaultCache>::*nolf_keep_Insert2)(uint32, const TCPQueryResponseC4&, LAlloc*)
    __attribute__((used)) = &CMoArray<TCPQueryResponseC4, DefaultCache>::Insert2;

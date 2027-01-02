// zTools: __caller_ip — returns the return address of the calling
// function's frame. Reconstructed from the shipped __cipp.obj: the inline
// asm forces a stack frame and reads the saved return address at [ebp+4].
#include "ztools.h"

#ifdef NOLFSRC_64
#include <intrin.h>

// Only for messages: the low half of the address will do.
unsigned long __caller_ip()
{
	return (unsigned long)(size_t)_ReturnAddress();
}
#else
unsigned long __caller_ip()
{
	unsigned long ip;

	__asm
	{
		mov eax, [ebp+4]
		mov ip, eax
	}

	return ip;
}
#endif

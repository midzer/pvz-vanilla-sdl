#ifndef __DEBUG_INCLUDED__
#define __DEBUG_INCLUDED__

#include "Common.h"
#include <cassert>

extern void SexyTraceFmt(const SexyChar* fmt ...);
extern void OutputDebug(const SexyChar* fmt ...);

#define DBG_ASSERTE(exp)	assert(exp)
#define DBG_ASSERT(exp)		assert(exp)

#endif //__DEBUG_INCLUDED__

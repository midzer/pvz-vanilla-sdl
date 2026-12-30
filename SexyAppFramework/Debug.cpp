#include "Common.h"
#include "Debug.h"

using namespace Sexy;

void SexyTraceFmt(const SexyChar* fmt ...)
{
	va_list argList;
	va_start(argList, fmt);
	vfprintf(stderr, fmt, argList);
	va_end(argList);
}

void OutputDebug(const SexyChar* fmt ...)
{
#ifndef NDEBUG
	va_list argList;
	va_start(argList, fmt);
	vfprintf(stderr, fmt, argList);
	va_end(argList);
#endif
}

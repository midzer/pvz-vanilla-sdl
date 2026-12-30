#include <time.h>
#include "TodDebug.h"
#include "TodCommon.h"
#include "../SexyAppFramework/SexyAppBase.h"

using namespace Sexy;

#ifdef _DEBUG
static std::string gLogFileName;

static void FormatLine(char* theBuffer, int theSize, const char* theFormat, va_list theArgList)
{
	int aCount = TodVsnprintf(theBuffer, theSize, theFormat, theArgList);
	if (aCount == 0 || theBuffer[aCount - 1] != '\n')
	{
		if (aCount + 1 >= theSize)
			aCount--;
		theBuffer[aCount] = '\n';
		theBuffer[aCount + 1] = '\0';
	}
}
#endif

//0x514EA0
void TodErrorMessageBox(const char* theMessage, const char* theTitle)
{
	TodTraceAndLog("%s.%s", theMessage, theTitle);
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, theTitle, theMessage, gSexyAppBase ? gSexyAppBase->mWindow : nullptr);
}

void* TodMalloc(int theSize)
{
	TOD_ASSERT(theSize > 0);
	return malloc(theSize);
}

void TodFree(void* theBlock)
{
	free(theBlock);
}

void TodAssertFailed(const char* theCondition, const char* theFile, int theLine, const char* theMsg, ...)
{
#ifdef _DEBUG
	char aFormattedMsg[1024];
	va_list argList;
	va_start(argList, theMsg);
	FormatLine(aFormattedMsg, sizeof(aFormattedMsg), theMsg, argList);
	va_end(argList);

	TodTraceAndLog("\n%s(%d)\nassertion failed: %s\n%s", theFile, theLine, theCondition, aFormattedMsg);
	abort();
#endif
}

void TodLog(const char* theFormat, ...)
{
#ifdef _DEBUG
	char aButter[1024];
	va_list argList;
	va_start(argList, theFormat);
	FormatLine(aButter, sizeof(aButter), theFormat, argList);
	va_end(argList);

	TodLogString(aButter);
#endif
}

void TodLogString(const char* theMsg)
{
#ifdef _DEBUG
	FILE* f = fopen(gLogFileName.c_str(), "a");
	if (f == nullptr)
		return;

	fputs(theMsg, f);
	fclose(f);
#endif
}

void TodTrace(const char* theFormat, ...)
{
#ifdef _DEBUG
	char aButter[1024];
	va_list argList;
	va_start(argList, theFormat);
	FormatLine(aButter, sizeof(aButter), theFormat, argList);
	va_end(argList);

	fputs(aButter, stderr);
#endif
}

void TodHesitationTrace(...)
{
}

void TodTraceAndLog(const char* theFormat, ...)
{
#ifdef _DEBUG
	char aButter[1024];
	va_list argList;
	va_start(argList, theFormat);
	FormatLine(aButter, sizeof(aButter), theFormat, argList);
	va_end(argList);

	fputs(aButter, stderr);
	TodLogString(aButter);
#endif
}

void TodTraceWithoutSpamming(const char* theFormat, ...)
{
#ifdef _DEBUG
	static time_t gLastTraceTime = 0;
	time_t aTime = time(nullptr);
	if (aTime <= gLastTraceTime)
		return;

	gLastTraceTime = aTime;
	char aButter[1024];
	va_list argList;
	va_start(argList, theFormat);
	FormatLine(aButter, sizeof(aButter), theFormat, argList);
	va_end(argList);

	fputs(aButter, stderr);
#endif
}

void TodAssertInitForApp()
{
#ifdef _DEBUG
	MkDir(GetAppDataFolder() + "userdata");
	gLogFileName = GetAppDataFolder() + "userdata/log.txt";

	time_t aClock = time(nullptr);
	TodLog("Started %s\n", asctime(localtime(&aClock)));
#endif
}

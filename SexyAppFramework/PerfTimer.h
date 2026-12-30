#ifndef __SEXY_PERFTIMER_H__
#define __SEXY_PERFTIMER_H__

#include "Common.h"

namespace Sexy
{

class PerfTimer 
{
protected:
	uint64_t mStart;
	double mDuration;
	bool mRunning;

	void CalcDuration();

public:
	PerfTimer();
	void Start(int theMillisecondsAgo = 0);
	void Stop();

	double GetDuration();	// in milliseconds
};

} // namespace Sexy

#endif

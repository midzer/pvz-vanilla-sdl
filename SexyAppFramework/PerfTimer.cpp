#include "PerfTimer.h"

using namespace Sexy;

PerfTimer::PerfTimer()
{
	mDuration = 0;
	mStart = 0;
	mRunning = false;
}

void PerfTimer::CalcDuration()
{
	// The start time can lie before the zero point of the counter, hence the signed difference.
	int64_t aTicks = (int64_t)(SDL_GetPerformanceCounter() - mStart);
	mDuration = (double)aTicks * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

void PerfTimer::Start(int theMillisecondsAgo)
{
	mRunning = true;
	mStart = SDL_GetPerformanceCounter() - theMillisecondsAgo * (int64_t)SDL_GetPerformanceFrequency() / 1000;
}

void PerfTimer::Stop()
{
	if (mRunning)
	{
		CalcDuration();
		mRunning = false;
	}
}

double PerfTimer::GetDuration()
{
	if (mRunning)
		CalcDuration();

	return mDuration;
}

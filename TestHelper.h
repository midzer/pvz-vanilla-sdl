#ifndef __TESTHELPER_H__
#define __TESTHELPER_H__

#ifdef PVZ_TEST_HELPER

// Lets a script play the game. Commands come line by line from the pipe that the environment
// variable PVZ_TEST_PIPE names, or on the web from the page (see TestHelper.cpp for the list).
// They are carried out between two frames, one after the other.
void TestHelperRun();

// Called for every frame, with the times in milliseconds
void TestHelperBeforeSwap();
void TestHelperFrame(double theUpdateTime, double theDrawTime, double theSwapTime);

// Makes the game run faster than real time
extern double gTestHelperSpeed;

#endif

#endif

#ifdef PVZ_TEST_HELPER

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "TestHelper.h"
#include "LawnApp.h"
#include "Lawn/Board.h"
#include "Lawn/Challenge.h"
#include "Lawn/Plant.h"
#include "Lawn/System/PlayerInfo.h"
#include "Lawn/Widget/GameSelector.h"
#include "Lawn/Widget/TitleScreen.h"
#include "ImageLib/ImageLib.h"
#include "SexyAppFramework/Dialog.h"
#include "SexyAppFramework/GLInterface.h"
#include "SexyAppFramework/WidgetManager.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

using namespace Sexy;

double gTestHelperSpeed = 1.0;

static std::string gInput;
static uint32_t gWaitUntil = 0;
static std::string gShotName;
static int gWaitForScene = -1;
static bool gDrawAlways = false;

struct FrameTimes
{
	double mInterval, mUpdate, mDraw, mSwap;
};
static std::vector<FrameTimes> gFrames;
static uint64_t gLastFrame = 0;
static double gDrawCalls = 0;

static void PushMouse(int theType, int x, int y, int theButton)
{
	int aWidth, aHeight;
	SDL_GetWindowSize(gLawnApp->mWindow, &aWidth, &aHeight);
	double aScale = min(aWidth / 800.0, aHeight / 600.0);
	x = (int)((aWidth - 800 * aScale) / 2 + x * aScale);
	y = (int)((aHeight - 600 * aScale) / 2 + y * aScale);

	SDL_Event anEvent = {};
	anEvent.type = theType;
	if (theType == SDL_MOUSEMOTION)
	{
		anEvent.motion.x = x;
		anEvent.motion.y = y;
	}
	else
	{
		anEvent.button.x = x;
		anEvent.button.y = y;
		anEvent.button.button = theButton;
		anEvent.button.clicks = 1;
	}
	SDL_PushEvent(&anEvent);
}

static double Percentile(std::vector<double>& theValues, double thePart)
{
	std::sort(theValues.begin(), theValues.end());
	return theValues[(size_t)((theValues.size() - 1) * thePart)];
}

static void PrintStats(const std::string& theLabel)
{
	if (gFrames.empty())
		return;

	std::vector<double> aValues[5];
	double aSums[5] = {};
	for (const FrameTimes& aFrame : gFrames)
	{
		double aParts[5] = { aFrame.mInterval, aFrame.mUpdate, aFrame.mDraw, aFrame.mSwap, aFrame.mUpdate + aFrame.mDraw };
		for (int i = 0; i < 5; i++)
		{
			aValues[i].push_back(aParts[i]);
			aSums[i] += aParts[i];
		}
	}

	std::string aText = StrFormat("stats %s: %d frames, %.1f fps, %.0f draw calls", theLabel.c_str(), (int)gFrames.size(),
		1000.0 * gFrames.size() / aSums[0], gDrawCalls / gFrames.size());
	const char* aNames[5] = { "interval", "update", "draw", "swap", "work" };
	for (int i = 0; i < 5; i++)
		aText += StrFormat(" | %s avg %.2f p50 %.2f p99 %.2f max %.2f", aNames[i], aSums[i] / gFrames.size(), Percentile(aValues[i], 0.5),
			Percentile(aValues[i], 0.99), Percentile(aValues[i], 1.0));
	printf("%s\n", aText.c_str());
	fflush(stdout);
	gFrames.clear();
	gDrawCalls = 0;
}

// move/click/rclick/down/up X Y, key CODE, text STRING
// wait MS               before the next command
// scene N               waits for this scene (see GameScenes), 0 = the title screen is ready
// shot FILE             writes the next frame as PNG
// stats LABEL           prints the frame times since the last call
// vsync N               0 doesn't wait for the screen, to measure the graphics card
// speed FACTOR          of the game
// level N               starts an adventure level
// mode N                starts a mini-game, puzzle or survival level (see GameMode)
// finished N            how often the adventure has been completed
// coins N, sun N
// zombies TYPE COUNT    adds zombies in all rows
// plants TYPE           fills the lawn
// cheat KEYS            the cheat keys that the board has built in
// state                 prints what is on the screen
// back                  returns to the main menu
// quit
static void RunCommand(const std::string& theLine)
{
	char aName[32] = {};
	int aLength = 0;
	if (sscanf(theLine.c_str(), "%31s %n", aName, &aLength) != 1)
		return;

	std::string aCommand = aName;
	std::string aRest = theLine.substr(min((size_t)aLength, theLine.size()));
	int a = 0, b = 0;
	sscanf(aRest.c_str(), "%d %d", &a, &b);
	LawnApp* anApp = gLawnApp;
	Board* aBoard = anApp->mBoard;

	if (aCommand == "move")
		PushMouse(SDL_MOUSEMOTION, a, b, 0);
	else if (aCommand == "down" || aCommand == "click" || aCommand == "rclick")
	{
		int aButton = aCommand == "rclick" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
		PushMouse(SDL_MOUSEMOTION, a, b, 0);
		PushMouse(SDL_MOUSEBUTTONDOWN, a, b, aButton);
		if (aCommand != "down")
			PushMouse(SDL_MOUSEBUTTONUP, a, b, aButton);
	}
	else if (aCommand == "up")
		PushMouse(SDL_MOUSEBUTTONUP, a, b, SDL_BUTTON_LEFT);
	else if (aCommand == "key")
	{
		SDL_Event anEvent = {};
		anEvent.key.keysym.sym = a != 0 ? a : SDL_GetKeyFromName(aRest.c_str());
		anEvent.type = SDL_KEYDOWN;
		SDL_PushEvent(&anEvent);
		anEvent.type = SDL_KEYUP;
		SDL_PushEvent(&anEvent);
	}
	else if (aCommand == "text")
	{
		for (char aChar : aRest)
			anApp->mWidgetManager->KeyChar(aChar);
	}
	else if (aCommand == "wait")
		gWaitUntil = SDL_GetTicks() + a;
	else if (aCommand == "scene")
		gWaitForScene = a;
	else if (aCommand == "shot")
	{
		gShotName = aRest;
		anApp->mWidgetManager->MarkAllDirty();
	}
	else if (aCommand == "stats")
		PrintStats(aRest);
	else if (aCommand == "vsync")
	{
		SDL_GL_SetSwapInterval(a);
		gDrawAlways = a == 0;
	}
	else if (aCommand == "speed")
		gTestHelperSpeed = atof(aRest.c_str());
	else if (aCommand == "level" || aCommand == "mode")
	{
		if (aCommand == "level")
			anApp->mPlayerInfo->mLevel = a;
		anApp->KillGameSelector();
		anApp->KillBoard();
		anApp->PreNewGame(aCommand == "level" ? GameMode::GAMEMODE_ADVENTURE : (GameMode)a, false);
	}
	else if (aCommand == "finished")
		anApp->mPlayerInfo->mFinishedAdventure = a;
	else if (aCommand == "coins")
		anApp->mPlayerInfo->mCoins = a;
	else if (aCommand == "sun" && aBoard)
		aBoard->mSunMoney = a;
	else if (aCommand == "zombies" && aBoard)
	{
		for (int i = 0; i < b; i++)
		{
			int aRow = i % (aBoard->StageHas6Rows() ? 6 : 5);
			if (aBoard->RowCanHaveZombieType(aRow, (ZombieType)a))
				aBoard->AddZombieInRow((ZombieType)a, aRow, 0);
		}
	}
	else if (aCommand == "plants" && aBoard)
	{
		for (int x = 0; x < 8; x++)
			for (int y = 0; y < 6; y++)
				if (aBoard->CanPlantAt(x, y, (SeedType)a) == PlantingReason::PLANTING_OK)
					aBoard->AddPlant(x, y, (SeedType)a, SeedType::SEED_NONE);
	}
	else if (aCommand == "cheat" && aBoard)
	{
		anApp->mDebugKeysEnabled = true;
		for (char aChar : aRest)
			aBoard->KeyChar(aChar);
		anApp->mDebugKeysEnabled = false;
	}
	else if (aCommand == "state")
	{
		printf("state: scene %d mode %d selector %d board %d dialogs", (int)anApp->mGameScene, (int)anApp->mGameMode, anApp->mGameSelector != nullptr, aBoard != nullptr);
		for (Dialog* aDialog : anApp->mDialogList)
			printf(" %d", aDialog->mId);
		if (aBoard)
			printf(" level %d sun %d plants %d zombies %d wave %d/%d paused %d", aBoard->mLevel, aBoard->mSunMoney, aBoard->mPlants.mSize,
				aBoard->mZombies.mSize, aBoard->mCurrentWave, aBoard->mNumWaves, aBoard->mPaused);
		if (anApp->mPlayerInfo)
			printf(" user %s coins %d level %d", anApp->mPlayerInfo->mName.c_str(), anApp->mPlayerInfo->mCoins, anApp->mPlayerInfo->mLevel);
		printf("\n");
		fflush(stdout);
	}
	else if (aCommand == "back")
		anApp->DoBackToMain();
	else if (aCommand == "quit")
	{
		SDL_Event anEvent = {};
		anEvent.type = SDL_QUIT;
		SDL_PushEvent(&anEvent);
	}
	else
		printf("not possible: %s\n", theLine.c_str());
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void TestHelperInput(const char* theText)
{
	gInput += theText;
	gInput += '\n';
}
#endif

void TestHelperRun()
{
	// Don't pause if the user works in another window meanwhile
	gLawnApp->mActive = true;
	gLawnApp->RehupFocus();
	if (gDrawAlways)
		gLawnApp->mWidgetManager->MarkAllDirty();

#ifndef __EMSCRIPTEN__
	static int aPipe = -2;
	if (aPipe == -2)
	{
		const char* aName = getenv("PVZ_TEST_PIPE");
		if (aName != nullptr)
			mkfifo(aName, 0600);
		aPipe = aName != nullptr ? open(aName, O_RDONLY | O_NONBLOCK) : -1;
	}

	char aBuffer[4096];
	ssize_t aCount;
	while (aPipe >= 0 && (aCount = read(aPipe, aBuffer, sizeof(aBuffer))) > 0)
		gInput.append(aBuffer, aCount);
#endif

	if (gWaitForScene >= 0)
	{
		if (gWaitForScene == 0 ? !gLawnApp->mTitleScreen || !gLawnApp->mTitleScreen->mLoadingComplete : (int)gLawnApp->mGameScene != gWaitForScene)
			return;
		gWaitForScene = -1;
	}

	size_t anEnd;
	while (gWaitForScene < 0 && SDL_GetTicks() >= gWaitUntil && gShotName.empty() && !gLawnApp->mShutdown && (anEnd = gInput.find('\n')) != std::string::npos)
	{
		std::string aLine = gInput.substr(0, anEnd);
		gInput.erase(0, anEnd + 1);
		RunCommand(aLine);
	}
}

void TestHelperBeforeSwap()
{
	if (gShotName.empty())
		return;

	ImageLib::Image anImage(800, 600);
	gLawnApp->mGLInterface->ReadScreen(&anImage);
	if (!ImageLib::WritePNGImage(gShotName, &anImage))
		printf("could not write %s\n", gShotName.c_str());
	gShotName.clear();
}

void TestHelperFrame(double theUpdateTime, double theDrawTime, double theSwapTime)
{
	uint64_t aNow = SDL_GetPerformanceCounter();
	double anInterval = (aNow - gLastFrame) * 1000.0 / SDL_GetPerformanceFrequency();
	if (gLastFrame != 0)
	{
		gFrames.push_back({ anInterval, theUpdateTime, theDrawTime, theSwapTime });
		gDrawCalls += gLawnApp->mGLInterface->mNumDrawCalls;
	}
	gLastFrame = aNow;
}

#endif

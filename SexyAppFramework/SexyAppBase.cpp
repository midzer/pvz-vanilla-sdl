#include "SexyAppBase.h"
#include "AudioDevice.h"
#include "Debug.h"
#include "Dialog.h"
#include "GLImage.h"
#include "GLInterface.h"
#include "Graphics.h"
#include "KeyCodes.h"
#include "MusicInterface.h"
#include "PropertiesParser.h"
#include "ResourceManager.h"
#include "SoundInstance.h"
#include "SoundManager.h"
#include "Widget.h"
#include "WidgetManager.h"
#include "../ImageLib/ImageLib.h"
#include "../PakLib/PakInterface.h"

#ifdef PVZ_TEST_HELPER
#include "../TestHelper.h"
#endif
#ifdef __EMSCRIPTEN__
#include "WebPage.h"
#endif

using namespace Sexy;

SexyAppBase* Sexy::gSexyAppBase = NULL;

static const int MAX_BACKLOG = 100;				// milliseconds that are caught up after a slow frame
static const int LOADING_TIME_PER_FRAME = 25;
static const int AUDIO_QUEUE = 40;				// milliseconds, plus what the device takes at once
static const int AUDIO_QUEUE_WHILE_LOADING = 300;

// Mouse cursors of 32 x 32 pixels in the format of Windows: an AND mask, then an XOR mask
static const uchar gFingerCursorData[] = {
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xe7, 0xff, 0xff, 0xff, 0xc3, 0xff, 0xff, 0xff, 0xc3, 0xff, 0xff, 0xff, 0xc3,
	0xff, 0xff, 0xff, 0xc3, 0xff, 0xff, 0xff, 0xc0, 0xff, 0xff, 0xff, 0xc0, 0x1f, 0xff, 0xff,
	0xc0, 0x07, 0xff, 0xff, 0xc0, 0x03, 0xff, 0xfc, 0x40, 0x01, 0xff, 0xfc, 0x00, 0x01, 0xff,
	0xfc, 0x00, 0x01, 0xff, 0xfc, 0x00, 0x01, 0xff, 0xff, 0x00, 0x01, 0xff, 0xff, 0x00, 0x01,
	0xff, 0xff, 0x80, 0x01, 0xff, 0xff, 0x80, 0x03, 0xff, 0xff, 0xc0, 0x03, 0xff, 0xff, 0xc0,
	0x03, 0xff, 0xff, 0xe0, 0x07, 0xff, 0xff, 0xe0, 0x07, 0xff, 0xff, 0xe0, 0x07, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18,
	0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00,
	0x18, 0x00, 0x00, 0x00, 0x1b, 0x00, 0x00, 0x00, 0x1b, 0x60, 0x00, 0x00, 0x1b, 0x68, 0x00,
	0x00, 0x1b, 0x6c, 0x00, 0x01, 0x9f, 0xec, 0x00, 0x01, 0xdf, 0xfc, 0x00, 0x00, 0xdf, 0xfc,
	0x00, 0x00, 0x5f, 0xfc, 0x00, 0x00, 0x7f, 0xfc, 0x00, 0x00, 0x3f, 0xfc, 0x00, 0x00, 0x3f,
	0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x0f, 0xf0, 0x00, 0x00,
	0x0f, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00
};

static const uchar gDraggingCursorData[] = {
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xfe, 0x7f, 0xff, 0xff, 0xfc, 0x0f, 0xff, 0xff, 0xf0, 0x07, 0xff, 0xff, 0xe0,
	0x01, 0xff, 0xff, 0xe0, 0x00, 0xff, 0xff, 0xe0, 0x00, 0xff, 0xff, 0xe0, 0x00, 0xff, 0xff,
	0xe0, 0x00, 0xff, 0xfe, 0x60, 0x00, 0xff, 0xfc, 0x20, 0x00, 0xff, 0xfc, 0x00, 0x00, 0xff,
	0xfe, 0x00, 0x00, 0xff, 0xfe, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x80, 0x00,
	0xff, 0xff, 0x80, 0x01, 0xff, 0xff, 0xc0, 0x01, 0xff, 0xff, 0xe0, 0x01, 0xff, 0xff, 0xf0,
	0x03, 0xff, 0xff, 0xf8, 0x03, 0xff, 0xff, 0xf8, 0x03, 0xff, 0xff, 0xf8, 0x03, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
	0x80, 0x00, 0x00, 0x01, 0xb0, 0x00, 0x00, 0x0d, 0xb0, 0x00, 0x00, 0x0d, 0xb6, 0x00, 0x00,
	0x0d, 0xb6, 0x00, 0x00, 0x0d, 0xb6, 0x00, 0x00, 0x0d, 0xb6, 0x00, 0x00, 0x0d, 0xb6, 0x00,
	0x01, 0x8d, 0xb6, 0x00, 0x01, 0xcf, 0xfe, 0x00, 0x00, 0xef, 0xfe, 0x00, 0x00, 0xff, 0xfe,
	0x00, 0x00, 0x7f, 0xfe, 0x00, 0x00, 0x3f, 0xfe, 0x00, 0x00, 0x3f, 0xfc, 0x00, 0x00, 0x1f,
	0xfc, 0x00, 0x00, 0x0f, 0xfc, 0x00, 0x00, 0x07, 0xf8, 0x00, 0x00, 0x03, 0xf8, 0x00, 0x00,
	0x03, 0xf8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00
};

SexyAppBase::SexyAppBase()
{
	gSexyAppBase = this;

	mProdName = "Product";
	mTitle = _S("SexyApp");
	mWindow = NULL;
	mPreferredX = -1;
	mPreferredY = -1;
	mWidth = 640;
	mHeight = 480;
	mIsWindowed = true;

	mGLInterface = NULL;
	mAudioDevice = NULL;
	mSoundManager = NULL;
	mMusicInterface = NULL;

	mMusicVolume = 0.85;
	mSfxVolume = 0.85;
	mMuteCount = 0;
	mAutoMuteCount = 0;

	for (int i = 0; i < 512; i++)
		mAdd8BitMaxTable[i] = min(i, 255);
	mCleanupSharedImages = false;

	mShutdown = false;
	mTimeLoaded = SDL_GetTicks();
	mLastTimerTime = mTimeLoaded;
	mLastUserInputTick = mTimeLoaded;

	mFrameTime = 10;
	mUpdateCount = 0;
	mPendingTime = 0.0;
	mLastFrameCounter = SDL_GetPerformanceCounter();

	mCursorNum = CURSOR_POINTER;
	for (int i = 0; i < NUM_CURSORS; i++)
		mCursors[i] = NULL;

	mMouseIn = false;
	mActive = true;
	mMinimized = false;
	mHasFocus = true;
	mCtrlDown = false;
	mAltDown = false;
	mDebugKeysEnabled = false;

	mLoadingStarted = false;
	mLoaded = false;
	mLoadingFailed = false;
	mNumLoadingTasks = 0;
	mCompletedLoadingTasks = 0;

	mWidgetManager = new WidgetManager(this);
	mResourceManager = new ResourceManager(this);
}

SexyAppBase::~SexyAppBase()
{
	SexyAppBase::Shutdown();
	ProcessSafeDeleteList();

	for (DialogMap::iterator anItr = mDialogMap.begin(); anItr != mDialogMap.end(); ++anItr)
	{
		mWidgetManager->RemoveWidget(anItr->second);
		delete anItr->second;
	}
	mDialogMap.clear();
	mDialogList.clear();

	delete mWidgetManager;
	delete mResourceManager;

	for (SharedImageMap::iterator anItr = mSharedImageMap.begin(); anItr != mSharedImageMap.end(); ++anItr)
		delete anItr->second.mImage;
	mSharedImageMap.clear();

	delete mAudioDevice;
	delete mMusicInterface;
	delete mSoundManager;

	for (int i = 0; i < NUM_CURSORS; i++)
		if (mCursors[i] != NULL)
			SDL_FreeCursor(mCursors[i]);

	delete mGLInterface;
	if (mWindow != NULL)
		SDL_DestroyWindow(mWindow);

	gSexyAppBase = NULL;
	SDL_Quit();
}

////////////////////////////////////////////////////////////////////////////////
// Start and end

void SexyAppBase::Init()
{
	if (FileExists("properties\\partner.xml"))
		LoadProperties("properties\\partner.xml", false);
	mProdName = SexyStringToString(GetString("ProdName", StringToSexyString(mProdName)));
#ifndef __EMSCRIPTEN__
	mIsWindowed = GetBoolean("DefaultWindowed", mIsWindowed);
#endif

	ReadSettings();

	uint32_t aSeed = (uint32_t) time(NULL) ^ (uint32_t) SDL_GetPerformanceCounter();
	SRand(aSeed);
	srand(aSeed);

	if (SDL_Init(SDL_INIT_VIDEO) != 0)
	{
		Popup(std::string("SDL could not be started: ") + SDL_GetError());
		exit(1);
	}

	mWidgetManager->Resize(Rect(0, 0, mWidth, mHeight), Rect(0, 0, mWidth, mHeight));

	MakeWindow();
	MakeCursors();
	SDL_StartTextInput();

	mAudioDevice = new AudioDevice();
	mSoundManager = new SoundManager();
	mMusicInterface = new MusicInterface();
	SetSfxVolume(mSfxVolume);
	SetMusicVolume(mMusicVolume);

	InitHook();
	ClearUpdateBacklog();
}

void SexyAppBase::MakeWindow()
{
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
	SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);

	uint32_t aFlags = SDL_WINDOW_OPENGL;
	int x = SDL_WINDOWPOS_CENTERED;
	int y = SDL_WINDOWPOS_CENTERED;
#ifndef __EMSCRIPTEN__
	aFlags |= SDL_WINDOW_RESIZABLE;
	if (!mIsWindowed)
		aFlags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
	if (mPreferredX != -1 || mPreferredY != -1)
	{
		// Only if it's still on a screen
		SDL_Rect aBounds;
		for (int i = 0; i < SDL_GetNumVideoDisplays(); i++)
			if (SDL_GetDisplayBounds(i, &aBounds) == 0 && mPreferredX >= aBounds.x && mPreferredX < aBounds.x + aBounds.w - 50 &&
				mPreferredY >= aBounds.y && mPreferredY < aBounds.y + aBounds.h - 50)
			{
				x = mPreferredX;
				y = mPreferredY;
			}
	}
#endif

	mWindow = SDL_CreateWindow(SexyStringToString(mTitle).c_str(), x, y, mWidth, mHeight, aFlags);
	if (mWindow == NULL)
	{
		Popup(std::string("The window could not be opened: ") + SDL_GetError());
		exit(1);
	}

	mGLInterface = new GLInterface(this);
	if (!mGLInterface->Init(mWindow))
		exit(1);

	mWidgetManager->mImage = mGLInterface->mScreenImage;
	mWidgetManager->MarkAllDirty();
}

void SexyAppBase::Shutdown()
{
	if (mShutdown)
		return;

	mShutdown = true;
	mPendingDialogResults.clear();

	if (mMusicInterface != NULL)
		mMusicInterface->StopAllMusic();
	if (mWindow != NULL)
		SDL_HideWindow(mWindow);

	WriteSettings();
}

void SexyAppBase::Popup(const std::string& theString)
{
	SDL_Log("%s", theString.c_str());
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, SexyStringToString(GetString("FATAL_ERROR", _S("Fatal Error"))).c_str(), theString.c_str(), mWindow);
}

////////////////////////////////////////////////////////////////////////////////
// Main loop

void SexyAppBase::ClearUpdateBacklog()
{
	mLastFrameCounter = SDL_GetPerformanceCounter();
	mPendingTime = 0.0;
}

void SexyAppBase::RunFrame()
{
	ProcessEvents();
#ifdef PVZ_TEST_HELPER
	TestHelperRun();
#endif
	ProcessSafeDeleteList();
	if (mShutdown)
		return;

	uint64_t aCounter = SDL_GetPerformanceCounter();
	mPendingTime += (aCounter - mLastFrameCounter) * 1000.0 / SDL_GetPerformanceFrequency();
#ifdef PVZ_TEST_HELPER
	mPendingTime += (aCounter - mLastFrameCounter) * 1000.0 / SDL_GetPerformanceFrequency() * (gTestHelperSpeed - 1.0);
	mPendingTime = min(mPendingTime, MAX_BACKLOG * gTestHelperSpeed);
#else
	mPendingTime = min(mPendingTime, MAX_BACKLOG);
#endif
	mLastFrameCounter = aCounter;
	mLastTimerTime = SDL_GetTicks();

	bool hasUpdated = false;
	while (mPendingTime >= mFrameTime)
	{
		mPendingTime -= mFrameTime;
		hasUpdated = true;

		UpdateFrames();
		ProcessSafeDeleteList();
		if (mShutdown)
			return;
	}

	ProcessLoading();
	if (mShutdown)
		return;

	mAudioDevice->Update(mSoundManager, mMusicInterface, (mLoadingStarted && !mLoaded) ? AUDIO_QUEUE_WHILE_LOADING : AUDIO_QUEUE);

#ifdef PVZ_TEST_HELPER
	mUpdateDuration = (SDL_GetPerformanceCounter() - aCounter) * 1000.0 / SDL_GetPerformanceFrequency();
#endif
	bool hasDrawn = !mMinimized && Draw();

#ifndef __EMSCRIPTEN__
	// If something was drawn, the swap has waited for the screen
	if (!hasDrawn && !hasUpdated)
		SDL_Delay(max(1, (int) (mFrameTime - mPendingTime)));
#else
	(void) hasDrawn;
	(void) hasUpdated;
#endif
}

bool SexyAppBase::Draw()
{
#ifdef PVZ_TEST_HELPER
	uint64_t aStart = SDL_GetPerformanceCounter();
#endif
	if (!mWidgetManager->DrawScreen())
		return false;

#ifdef PVZ_TEST_HELPER
	mGLInterface->Flush();
	uint64_t aSwapStart = SDL_GetPerformanceCounter();
	TestHelperBeforeSwap();
#endif
	mGLInterface->Redraw();
#ifdef PVZ_TEST_HELPER
	double aFactor = 1000.0 / SDL_GetPerformanceFrequency();
	TestHelperFrame(mUpdateDuration, (aSwapStart - aStart) * aFactor, (SDL_GetPerformanceCounter() - aSwapStart) * aFactor);
#endif
	return true;
}

void SexyAppBase::UpdateFrames()
{
	mUpdateCount++;

	if (!mMinimized)
		mWidgetManager->UpdateFrame();

	mMusicInterface->Update();
	CleanSharedImages();
}

void SexyAppBase::StartLoading()
{
	mLoadingStarted = true;
}

void SexyAppBase::ProcessLoading()
{
	if (!mLoadingStarted || mLoaded)
		return;

	uint32_t aStart = SDL_GetTicks();
	do
	{
		mLoaded = LoadingStep();
		if (mLoadingFailed)
			ShowResourceError(true);
	}
	while (!mLoaded && SDL_GetTicks() - aStart < (uint32_t) LOADING_TIME_PER_FRAME);

	if (mLoaded)
		LoadingFinished();
}

double SexyAppBase::GetLoadingProgress()
{
	if (mLoaded)
		return 1.0;
	if (!mLoadingStarted || mNumLoadingTasks == 0)
		return 0.0;

	return min(mCompletedLoadingTasks / (double) mNumLoadingTasks, 1.0);
}

void SexyAppBase::SafeDeleteWidget(Widget* theWidget)
{
	mSafeDeleteList.push_back(theWidget);
}

void SexyAppBase::ProcessSafeDeleteList()
{
	// Whoever waits for a dialog may still look at it, so this has to come first
	ProcessDialogResults();

	while (!mSafeDeleteList.empty())
	{
		Widget* aWidget = mSafeDeleteList.front();
		mSafeDeleteList.pop_front();
		delete aWidget;
	}
}

////////////////////////////////////////////////////////////////////////////////
// Input

static KeyCode GetKeyCode(SDL_Keycode theKey)
{
	if (theKey >= SDLK_a && theKey <= SDLK_z)
		return (KeyCode) ('A' + (theKey - SDLK_a));
	if (theKey >= SDLK_0 && theKey <= SDLK_9)
		return (KeyCode) theKey;
	if (theKey >= SDLK_F1 && theKey <= SDLK_F12)
		return (KeyCode) (KEYCODE_F1 + (theKey - SDLK_F1));
	if (theKey >= SDLK_KP_1 && theKey <= SDLK_KP_9)
		return (KeyCode) (KEYCODE_NUMPAD1 + (theKey - SDLK_KP_1));

	switch (theKey)
	{
	case SDLK_BACKSPACE:	return KEYCODE_BACK;
	case SDLK_TAB:			return KEYCODE_TAB;
	case SDLK_RETURN:
	case SDLK_KP_ENTER:		return KEYCODE_RETURN;
	case SDLK_ESCAPE:		return KEYCODE_ESCAPE;
	case SDLK_SPACE:		return KEYCODE_SPACE;
	case SDLK_PAGEUP:		return KEYCODE_PRIOR;
	case SDLK_PAGEDOWN:		return KEYCODE_NEXT;
	case SDLK_END:			return KEYCODE_END;
	case SDLK_HOME:			return KEYCODE_HOME;
	case SDLK_LEFT:			return KEYCODE_LEFT;
	case SDLK_UP:			return KEYCODE_UP;
	case SDLK_RIGHT:		return KEYCODE_RIGHT;
	case SDLK_DOWN:			return KEYCODE_DOWN;
	case SDLK_INSERT:		return KEYCODE_INSERT;
	case SDLK_DELETE:		return KEYCODE_DELETE;
	case SDLK_LSHIFT:
	case SDLK_RSHIFT:		return KEYCODE_SHIFT;
	case SDLK_LCTRL:
	case SDLK_RCTRL:		return KEYCODE_CONTROL;
	case SDLK_LALT:
	case SDLK_RALT:			return KEYCODE_MENU;
	case SDLK_PAUSE:		return KEYCODE_PAUSE;
	case SDLK_CAPSLOCK:		return KEYCODE_CAPITAL;
	case SDLK_KP_0:			return KEYCODE_NUMPAD0;
	case SDLK_KP_MULTIPLY:	return KEYCODE_MULTIPLY;
	case SDLK_KP_PLUS:		return KEYCODE_ADD;
	case SDLK_KP_MINUS:		return KEYCODE_SUBTRACT;
	case SDLK_KP_PERIOD:	return KEYCODE_DECIMAL;
	case SDLK_KP_DIVIDE:	return KEYCODE_DIVIDE;
	default:				return KEYCODE_UNKNOWN;
	}
}

void SexyAppBase::ProcessKeyDown(const SDL_KeyboardEvent& theEvent)
{
	SDL_Keycode aSym = theEvent.keysym.sym;
	mCtrlDown = (theEvent.keysym.mod & KMOD_CTRL) != 0;
	mAltDown = (theEvent.keysym.mod & KMOD_ALT) != 0;
	mLastUserInputTick = mLastTimerTime;

	if (aSym == SDLK_F11 || (aSym == SDLK_RETURN && mAltDown))
	{
		if (theEvent.repeat == 0)
			SwitchScreenMode(!mIsWindowed);
		return;
	}

	KeyCode aKey = GetKeyCode(aSym);
	if (aKey == 'D' && mCtrlDown && mAltDown && theEvent.repeat == 0)
		mDebugKeysEnabled = !mDebugKeysEnabled;
	if (mDebugKeysEnabled && DebugKeyDown(aKey))
		return;

	if (aKey != KEYCODE_UNKNOWN)
		mWidgetManager->KeyDown(aKey);

	// Characters that SDL doesn't treat as text
	if (aSym == SDLK_BACKSPACE || aSym == SDLK_TAB || aSym == SDLK_ESCAPE)
		mWidgetManager->KeyChar((SexyChar) aSym);
	else if (aKey == KEYCODE_RETURN)
		mWidgetManager->KeyChar(_S('\r'));
	else if (mCtrlDown && !mAltDown && aSym >= SDLK_a && aSym <= SDLK_z)
		mWidgetManager->KeyChar((SexyChar) (aSym - SDLK_a + 1));
}

void SexyAppBase::ProcessMouse(int x, int y, int theButton, bool isDown)
{
	mGLInterface->RemapMouse(x, y);
	mLastUserInputTick = mLastTimerTime;
	mWidgetManager->MouseMove(x, y);

	if (!mMouseIn)
	{
		mMouseIn = true;
		EnforceCursor();
	}

	if (theButton != 0)
	{
		if (isDown)
			mWidgetManager->MouseDown(x, y, theButton);
		else
			mWidgetManager->MouseUp(x, y, theButton);
	}
}

void SexyAppBase::ProcessEvents()
{
	SDL_Event anEvent;
	while (!mShutdown && SDL_PollEvent(&anEvent))
	{
		switch (anEvent.type)
		{
		case SDL_QUIT:
			CloseRequestAsync();
			Shutdown();
			break;

		case SDL_WINDOWEVENT:
			switch (anEvent.window.event)
			{
			case SDL_WINDOWEVENT_FOCUS_GAINED:
				mActive = true;
				ClearKeysDown();
				RehupFocus();
				break;
			case SDL_WINDOWEVENT_FOCUS_LOST:
				mActive = false;
				RehupFocus();
				break;
			case SDL_WINDOWEVENT_MINIMIZED:
			case SDL_WINDOWEVENT_HIDDEN:
				mMinimized = true;
				RehupFocus();
				break;
			case SDL_WINDOWEVENT_RESTORED:
			case SDL_WINDOWEVENT_SHOWN:
			case SDL_WINDOWEVENT_MAXIMIZED:
				mMinimized = false;
				RehupFocus();
				mWidgetManager->MarkAllDirty();
				break;
			case SDL_WINDOWEVENT_EXPOSED:
			case SDL_WINDOWEVENT_SIZE_CHANGED:
				mWidgetManager->MarkAllDirty();
				break;
			case SDL_WINDOWEVENT_MOVED:
				if (mIsWindowed)
				{
					mPreferredX = anEvent.window.data1;
					mPreferredY = anEvent.window.data2;
				}
				break;
			case SDL_WINDOWEVENT_LEAVE:
				if (mMouseIn)
				{
					mMouseIn = false;
					mWidgetManager->MouseExit(mWidgetManager->mLastMouseX, mWidgetManager->mLastMouseY);
				}
				break;
			}
			break;

		case SDL_MOUSEMOTION:
			ProcessMouse(anEvent.motion.x, anEvent.motion.y, 0, false);
			break;

		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP:
			{
				// Right buttons are negative, and +-2 is the second press of a double click
				bool isDown = anEvent.type == SDL_MOUSEBUTTONDOWN;
				bool isDouble = isDown && anEvent.button.clicks > 0 && anEvent.button.clicks % 2 == 0;
				int aButton;
				if (anEvent.button.button == SDL_BUTTON_LEFT)
					aButton = isDouble ? 2 : 1;
				else if (anEvent.button.button == SDL_BUTTON_RIGHT)
					aButton = isDouble ? -2 : -1;
				else if (anEvent.button.button == SDL_BUTTON_MIDDLE)
					aButton = 3;
				else
					break;
				ProcessMouse(anEvent.button.x, anEvent.button.y, aButton, isDown);
			}
			break;

		case SDL_MOUSEWHEEL:
			if (anEvent.wheel.y != 0)
				mWidgetManager->MouseWheel(anEvent.wheel.y);
			break;

		case SDL_KEYDOWN:
			ProcessKeyDown(anEvent.key);
			break;

		case SDL_KEYUP:
			{
				mCtrlDown = (anEvent.key.keysym.mod & KMOD_CTRL) != 0;
				mAltDown = (anEvent.key.keysym.mod & KMOD_ALT) != 0;
				mLastUserInputTick = mLastTimerTime;
				KeyCode aKey = GetKeyCode(anEvent.key.keysym.sym);
				if (aKey != KEYCODE_UNKNOWN)
					mWidgetManager->KeyUp(aKey);
			}
			break;

		case SDL_TEXTINPUT:
			// The game's fonts have the characters of Latin-1
			mLastUserInputTick = mLastTimerTime;
			for (const uchar* aText = (const uchar*) anEvent.text.text; *aText != 0; aText++)
			{
				if (*aText < 0x80)
					mWidgetManager->KeyChar((SexyChar) *aText);
				else if ((*aText == 0xC2 || *aText == 0xC3) && (aText[1] & 0xC0) == 0x80)
				{
					mWidgetManager->KeyChar((SexyChar) (((*aText & 3) << 6) | (aText[1] & 0x3F)));
					aText++;
				}
			}
			break;
		}
	}
}

void SexyAppBase::RehupFocus()
{
	bool wantHasFocus = mActive && !mMinimized;
	if (wantHasFocus == mHasFocus)
		return;

	mHasFocus = wantHasFocus;
	if (mHasFocus)
	{
		Unmute(true);
		mWidgetManager->GotFocus();
		GotFocus();
	}
	else
	{
		Mute(true);
		mWidgetManager->LostFocus();
		LostFocus();
		mWidgetManager->DoMouseUps();
	}
}

void SexyAppBase::ClearKeysDown()
{
	for (int aKeyNum = 0; aKeyNum < 0xFF; aKeyNum++)
		mWidgetManager->mKeyDown[aKeyNum] = false;

	mCtrlDown = false;
	mAltDown = false;
}

void SexyAppBase::SwitchScreenMode(bool wantWindowed)
{
	if (mIsWindowed == wantWindowed)
		return;

#ifdef __EMSCRIPTEN__
	WebSetFullscreen(!wantWindowed);		// the page calls back if it worked
#else
	mIsWindowed = wantWindowed;
	if (SDL_SetWindowFullscreen(mWindow, wantWindowed ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
		mIsWindowed = !wantWindowed;
	mWidgetManager->MarkAllDirty();
	ClearKeysDown();
	ClearUpdateBacklog();
	ScreenModeSwitched();
#endif
}

static SDL_Cursor* MakeCursor(const uchar* theData, int theHotX, int theHotY)
{
	const int SIZE = 32 * 32 / 8;
	uchar aData[SIZE], aMask[SIZE];
	for (int i = 0; i < SIZE; i++)
	{
		aMask[i] = ~theData[i];
		aData[i] = aMask[i] & ~theData[SIZE + i];
	}
	return SDL_CreateCursor(aData, aMask, 32, 32, theHotX, theHotY);
}

void SexyAppBase::MakeCursors()
{
	mCursors[CURSOR_POINTER] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
	mCursors[CURSOR_HAND] = MakeCursor(gFingerCursorData, 11, 4);
	mCursors[CURSOR_DRAGGING] = MakeCursor(gDraggingCursorData, 15, 10);
	mCursors[CURSOR_TEXT] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_IBEAM);
	mCursors[CURSOR_CIRCLE_SLASH] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NO);
	mCursors[CURSOR_SIZEALL] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEALL);
	mCursors[CURSOR_SIZENESW] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENESW);
	mCursors[CURSOR_SIZENS] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENS);
	mCursors[CURSOR_SIZENWSE] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENWSE);
	mCursors[CURSOR_SIZEWE] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEWE);
	mCursors[CURSOR_WAIT] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_WAIT);
}

void SexyAppBase::SetCursor(int theCursorNum)
{
	if (mCursorNum == theCursorNum)
		return;

	mCursorNum = theCursorNum;
	EnforceCursor();
}

int SexyAppBase::GetCursor()
{
	return mCursorNum;
}

void SexyAppBase::EnforceCursor()
{
	if (mCursorNum == CURSOR_NONE || mCursorNum == CURSOR_CUSTOM)
		SDL_ShowCursor(SDL_DISABLE);
	else
	{
		if (mCursors[mCursorNum] != NULL)
			SDL_SetCursor(mCursors[mCursorNum]);
		SDL_ShowCursor(SDL_ENABLE);
	}
}

void SexyAppBase::CopyToClipboard(const std::string& theString)
{
	SDL_SetClipboardText(theString.c_str());
}

std::string	SexyAppBase::GetClipboard()
{
	char* aText = SDL_GetClipboardText();
	std::string aString = aText != NULL ? aText : "";
	SDL_free(aText);
	return aString;
}

////////////////////////////////////////////////////////////////////////////////
// Dialogs

Dialog* SexyAppBase::NewDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	return new Dialog(NULL, NULL, theDialogId, isModal, theDialogHeader, theDialogLines, theDialogFooter, theButtonMode);
}

Dialog* SexyAppBase::DoDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	KillDialog(theDialogId);

	Dialog* aDialog = NewDialog(theDialogId, isModal, theDialogHeader, theDialogLines, theDialogFooter, theButtonMode);
	AddDialog(theDialogId, aDialog);
	return aDialog;
}

Dialog*	SexyAppBase::GetDialog(int theDialogId)
{
	DialogMap::iterator anItr = mDialogMap.find(theDialogId);
	return anItr != mDialogMap.end() ? anItr->second : NULL;
}

bool SexyAppBase::KillDialog(int theDialogId, bool removeWidget, bool deleteWidget)
{
	DialogMap::iterator anItr = mDialogMap.find(theDialogId);
	if (anItr == mDialogMap.end())
		return false;

	Dialog* aDialog = anItr->second;

	// Whoever waits for the result gets it before the dialog is deleted
	if (aDialog->mResultHandler)
	{
		std::function<void(int)> aHandler = std::move(aDialog->mResultHandler);
		aDialog->mResultHandler = nullptr;
		int aResult = aDialog->mResult;
		mPendingDialogResults.push_back([aHandler, aResult] { aHandler(aResult); });
	}

	DialogList::iterator aListItr = std::find(mDialogList.begin(), mDialogList.end(), aDialog);
	if (aListItr != mDialogList.end())
		mDialogList.erase(aListItr);
	mDialogMap.erase(anItr);

	if (removeWidget || deleteWidget)
		mWidgetManager->RemoveWidget(aDialog);

	if (aDialog->IsModal())
	{
		ModalClose();
		mWidgetManager->RemoveBaseModal(aDialog);
	}

	if (deleteWidget)
		SafeDeleteWidget(aDialog);

	return true;
}

bool SexyAppBase::KillDialog(int theDialogId)
{
	return KillDialog(theDialogId, true, true);
}

bool SexyAppBase::KillDialog(Dialog* theDialog)
{
	return KillDialog(theDialog->mId);
}

int SexyAppBase::GetDialogCount()
{
	return mDialogMap.size();
}

void SexyAppBase::AddDialog(int theDialogId, Dialog* theDialog)
{
	KillDialog(theDialogId);

	if (theDialog->mWidth == 0)
	{
		// Set the dialog position ourselves
		int aWidth = mWidth / 2;
		theDialog->Resize((mWidth - aWidth) / 2, mHeight / 5, aWidth, theDialog->GetPreferredHeight(aWidth));
	}

	mDialogMap.insert(DialogMap::value_type(theDialogId, theDialog));
	mDialogList.push_back(theDialog);

	mWidgetManager->AddWidget(theDialog);
	if (theDialog->IsModal())
	{
		mWidgetManager->AddBaseModal(theDialog);
		ModalOpen();
	}
}

void SexyAppBase::AddDialog(Dialog* theDialog)
{
	AddDialog(theDialog->mId, theDialog);
}

void SexyAppBase::DialogButtonPress(int theDialogId, int theButtonId)
{
	if (theButtonId == Dialog::ID_YES)
		ButtonPress(2000 + theDialogId);
	else if (theButtonId == Dialog::ID_NO)
		ButtonPress(3000 + theDialogId);
}

void SexyAppBase::DialogButtonDepress(int theDialogId, int theButtonId)
{
	if (theButtonId == Dialog::ID_YES)
		ButtonDepress(2000 + theDialogId);
	else if (theButtonId == Dialog::ID_NO)
		ButtonDepress(3000 + theDialogId);
}

void SexyAppBase::ProcessDialogResults()
{
	// Dialogs that somebody waits for close themselves once they have a result
	bool hasFound;
	do
	{
		hasFound = false;
		for (DialogList::iterator anItr = mDialogList.begin(); anItr != mDialogList.end(); ++anItr)
			if ((*anItr)->mResultHandler && (*anItr)->mResult != Dialog::NO_RESULT)
			{
				KillDialog((*anItr)->mId);
				hasFound = true;
				break;
			}
	}
	while (hasFound);

	while (!mPendingDialogResults.empty() && !mShutdown)
	{
		std::function<void()> aHandler = std::move(mPendingDialogResults.front());
		mPendingDialogResults.pop_front();
		aHandler();
	}
}

////////////////////////////////////////////////////////////////////////////////
// Sound

void SexyAppBase::PlaySample(int theSoundNum)
{
	SoundInstance* aSoundInstance = mSoundManager->GetSoundInstance(theSoundNum);
	if (aSoundInstance != NULL)
		aSoundInstance->Play(false, true);
}

void SexyAppBase::PlaySample(int theSoundNum, int thePan)
{
	SoundInstance* aSoundInstance = mSoundManager->GetSoundInstance(theSoundNum);
	if (aSoundInstance != NULL)
	{
		aSoundInstance->SetPan(thePan);
		aSoundInstance->Play(false, true);
	}
}

bool SexyAppBase::IsMuted()
{
	return mMuteCount > 0;
}

void SexyAppBase::Mute(bool autoMute)
{
	mMuteCount++;
	if (autoMute)
		mAutoMuteCount++;

	SetMusicVolume(mMusicVolume);
	SetSfxVolume(mSfxVolume);
}

void SexyAppBase::Unmute(bool autoMute)
{
	if (mMuteCount > 0)
	{
		mMuteCount--;
		if (autoMute)
			mAutoMuteCount--;
	}

	SetMusicVolume(mMusicVolume);
	SetSfxVolume(mSfxVolume);
}

double SexyAppBase::GetMusicVolume()
{
	return mMusicVolume;
}

void SexyAppBase::SetMusicVolume(double theVolume)
{
	mMusicVolume = theVolume;
	if (mMusicInterface != NULL)
		mMusicInterface->SetVolume((mMuteCount > 0) ? 0.0 : mMusicVolume);
}

double SexyAppBase::GetSfxVolume()
{
	return mSfxVolume;
}

void SexyAppBase::SetSfxVolume(double theVolume)
{
	mSfxVolume = theVolume;
	if (mSoundManager != NULL)
		mSoundManager->SetVolume((mMuteCount > 0) ? 0.0 : mSfxVolume);
}

////////////////////////////////////////////////////////////////////////////////
// Images

GLImage* SexyAppBase::GetImage(const std::string& theFileName)
{
	ImageLib::Image* aLoadedImage = ImageLib::GetImage(theFileName, true);
	if (aLoadedImage == NULL)
		return NULL;

	GLImage* anImage = new GLImage(mGLInterface);
	anImage->mFilePath = theFileName;
	anImage->TakeBits(aLoadedImage->mBits, aLoadedImage->mWidth, aLoadedImage->mHeight);
	aLoadedImage->mBits = NULL;
	delete aLoadedImage;
	return anImage;
}

SharedImageRef SexyAppBase::GetSharedImage(const std::string& theFileName, const std::string& theVariant, bool* isNew)
{
	SharedImageMap::key_type aKey(StringToUpper(theFileName), StringToUpper(theVariant));
	std::pair<SharedImageMap::iterator, bool> aResultPair = mSharedImageMap.insert(SharedImageMap::value_type(aKey, SharedImage()));
	SharedImageRef aSharedImageRef(&aResultPair.first->second);

	if (isNew != NULL)
		*isNew = aResultPair.second;

	if (aResultPair.second)
	{
		// Pass in a '!' as the first char of the file name to create a new image
		if ((theFileName.length() > 0) && (theFileName[0] == '!'))
			aSharedImageRef.mSharedImage->mImage = new GLImage(mGLInterface);
		else
			aSharedImageRef.mSharedImage->mImage = GetImage(theFileName);
	}

	return aSharedImageRef;
}

void SexyAppBase::CleanSharedImages()
{
	if (!mCleanupSharedImages)
		return;

	// Delete shared images with reference counts of 0
	// This doesn't occur in ~SharedImageRef because sometimes we can not only access the image
	//  through the SharedImageRef returned by GetSharedImage, but also by calling GetSharedImage
	//  again with the same params -- so we can have instances where we do the 'final' deref on
	//  an image but immediately re-request it via GetSharedImage
	SharedImageMap::iterator anItr = mSharedImageMap.begin();
	while (anItr != mSharedImageMap.end())
	{
		if (anItr->second.mRefCount == 0)
		{
			delete anItr->second.mImage;
			anItr = mSharedImageMap.erase(anItr);
		}
		else
			++anItr;
	}

	mCleanupSharedImages = false;
}

GLImage* SexyAppBase::CopyImage(Image* theImage, const Rect& theRect)
{
	GLImage* anImage = new GLImage(mGLInterface);
	anImage->Create(theRect.mWidth, theRect.mHeight);

	Graphics g(anImage);
	g.DrawImage(theImage, -theRect.mX, -theRect.mY);

	anImage->CopyAttributes(theImage);
	return anImage;
}

GLImage* SexyAppBase::CopyImage(Image* theImage)
{
	return CopyImage(theImage, Rect(0, 0, theImage->GetWidth(), theImage->GetHeight()));
}

void SexyAppBase::RemoveMemoryImage(MemoryImage* theMemoryImage)
{
	if (mGLInterface != NULL)
		mGLInterface->RemoveMemoryImage(theMemoryImage);
}

////////////////////////////////////////////////////////////////////////////////
// Properties and resources

bool SexyAppBase::LoadProperties(const std::string& theFileName, bool required)
{
	Buffer aBuffer;
	if (!ReadBufferFromFile(theFileName, &aBuffer))
	{
		if (required)
			Popup("Unable to open properties file " + theFileName);
		return !required;
	}

	PropertiesParser aPropertiesParser(this);
	if (!aPropertiesParser.ParsePropertiesBuffer(aBuffer))
	{
		Popup(SexyStringToString(aPropertiesParser.GetErrorText()));
		return false;
	}
	return true;
}

void SexyAppBase::LoadResourceManifest()
{
	if (!mResourceManager->ParseResourcesFile("properties\\resources.xml"))
		ShowResourceError(true);
}

void SexyAppBase::ShowResourceError(bool doExit)
{
	Popup(SexyStringToString(mResourceManager->GetErrorText()));
	if (doExit)
		exit(1);
}

bool SexyAppBase::GetBoolean(const std::string& theId, bool theDefault)
{
	StringBoolMap::iterator anItr = mBoolProperties.find(theId);
	return anItr != mBoolProperties.end() ? anItr->second : theDefault;
}

int SexyAppBase::GetInteger(const std::string& theId, int theDefault)
{
	StringIntMap::iterator anItr = mIntProperties.find(theId);
	return anItr != mIntProperties.end() ? anItr->second : theDefault;
}

double SexyAppBase::GetDouble(const std::string& theId, double theDefault)
{
	StringDoubleMap::iterator anItr = mDoubleProperties.find(theId);
	return anItr != mDoubleProperties.end() ? anItr->second : theDefault;
}

SexyString SexyAppBase::GetString(const std::string& theId, const SexyString& theDefault)
{
	StringWStringMap::iterator anItr = mStringProperties.find(theId);
	return anItr != mStringProperties.end() ? WStringToSexyString(anItr->second) : theDefault;
}

StringVector SexyAppBase::GetStringVector(const std::string& theId)
{
	StringStringVectorMap::iterator anItr = mStringVectorProperties.find(theId);
	return anItr != mStringVectorProperties.end() ? anItr->second : StringVector();
}

void SexyAppBase::SetString(const std::string& theId, const std::wstring& theValue)
{
	mStringProperties[theId] = theValue;
}

void SexyAppBase::SetBoolean(const std::string& theId, bool theValue)
{
	mBoolProperties[theId] = theValue;
}

void SexyAppBase::SetInteger(const std::string& theId, int theValue)
{
	mIntProperties[theId] = theValue;
}

void SexyAppBase::SetDouble(const std::string& theId, double theValue)
{
	mDoubleProperties[theId] = theValue;
}

////////////////////////////////////////////////////////////////////////////////
// Files and settings

bool SexyAppBase::WriteBytesToFile(const std::string& theFileName, const void *theData, uint32_t theDataLen)
{
	MkDir(GetFileDir(theFileName));
	PFILE* aFile = p_fopen(theFileName.c_str(), "wb");
	if (aFile == NULL)
		return false;

	bool success = fwrite(theData, 1, theDataLen, aFile) == theDataLen;
	success = p_fclose(aFile) == 0 && success;
#ifdef __EMSCRIPTEN__
	WebFileChanged(theFileName);
#endif
	return success;
}

bool SexyAppBase::WriteBufferToFile(const std::string& theFileName, const Buffer* theBuffer)
{
	return WriteBytesToFile(theFileName, theBuffer->GetDataPtr(), theBuffer->GetDataLen());
}

bool SexyAppBase::ReadBufferFromFile(const std::string& theFileName, Buffer* theBuffer)
{
	PFILE* aFile = p_fopen(theFileName.c_str(), "rb");
	if (aFile == NULL)
		return false;

	p_fseek(aFile, 0, SEEK_END);
	int aFileSize = p_ftell(aFile);
	p_fseek(aFile, 0, SEEK_SET);

	std::vector<uchar> aData(aFileSize);
	bool success = (int) p_fread(aData.data(), 1, aFileSize, aFile) == aFileSize;
	p_fclose(aFile);

	theBuffer->Clear();
	theBuffer->SetData(aData.data(), aFileSize);
	return success;
}

bool SexyAppBase::FileExists(const std::string& theFileName)
{
	return Sexy::FileExists(theFileName);
}

bool SexyAppBase::EraseFile(const std::string& theFileName)
{
	bool success = remove(ResolvePath(theFileName).c_str()) == 0;
#ifdef __EMSCRIPTEN__
	WebFileChanged(theFileName);
#endif
	return success;
}

static std::string GetSettingsFileName()
{
	return GetAppDataFolder() + "userdata/settings.txt";
}

void SexyAppBase::ReadSettings()
{
	// One "name=value" on each line
	Buffer aBuffer;
	if (FileExists(GetSettingsFileName()) && ReadBufferFromFile(GetSettingsFileName(), &aBuffer))
		while (!aBuffer.AtEnd())
		{
			std::string aLine = aBuffer.ReadLine();
			size_t aPos = aLine.find('=');
			if (aPos != std::string::npos)
				mSettings[aLine.substr(0, aPos)] = aLine.substr(aPos + 1);
		}

	int anInt;
	if (ReadSettingInteger("MusicVolume", &anInt))
		mMusicVolume = anInt / 100.0;
	if (ReadSettingInteger("SfxVolume", &anInt))
		mSfxVolume = anInt / 100.0;
	if (ReadSettingInteger("Muted", &anInt))
		mMuteCount = anInt;
#ifndef __EMSCRIPTEN__
	if (ReadSettingInteger("ScreenMode", &anInt))
		mIsWindowed = anInt == 0;
	ReadSettingInteger("PreferredX", &mPreferredX);
	ReadSettingInteger("PreferredY", &mPreferredY);
#endif
}

void SexyAppBase::WriteSettings()
{
	WriteSettingInteger("MusicVolume", (int) (mMusicVolume * 100 + 0.5));
	WriteSettingInteger("SfxVolume", (int) (mSfxVolume * 100 + 0.5));
	WriteSettingInteger("Muted", (mMuteCount - mAutoMuteCount > 0) ? 1 : 0);
	WriteSettingInteger("ScreenMode", mIsWindowed ? 0 : 1);
	WriteSettingInteger("PreferredX", mPreferredX);
	WriteSettingInteger("PreferredY", mPreferredY);

	std::string aText;
	for (StringStringMap::iterator anItr = mSettings.begin(); anItr != mSettings.end(); ++anItr)
		aText += anItr->first + "=" + anItr->second + "\n";

	// Without a change there is nothing to do
	Buffer aBuffer;
	if (FileExists(GetSettingsFileName()) && ReadBufferFromFile(GetSettingsFileName(), &aBuffer) &&
		aText == std::string((const char*) aBuffer.GetDataPtr(), aBuffer.GetDataLen()))
		return;

	WriteBytesToFile(GetSettingsFileName(), aText.data(), aText.size());
}

bool SexyAppBase::ReadSettingString(const std::string& theName, std::string* theString)
{
	StringStringMap::iterator anItr = mSettings.find(theName);
	if (anItr == mSettings.end())
		return false;

	*theString = anItr->second;
	return true;
}

bool SexyAppBase::ReadSettingInteger(const std::string& theName, int* theValue)
{
	std::string aString;
	return ReadSettingString(theName, &aString) && sscanf(aString.c_str(), "%d", theValue) == 1;
}

void SexyAppBase::WriteSettingString(const std::string& theName, const std::string& theString)
{
	mSettings[theName] = theString;
}

void SexyAppBase::WriteSettingInteger(const std::string& theName, int theValue)
{
	mSettings[theName] = StrFormat("%d", theValue);
}

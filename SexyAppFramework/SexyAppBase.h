#ifndef __SEXYAPPBASE_H__
#define __SEXYAPPBASE_H__

#include "Common.h"
#include "Rect.h"
#include "Color.h"
#include "ButtonListener.h"
#include "DialogListener.h"
#include "Buffer.h"
#include "SharedImage.h"

namespace Sexy
{

class WidgetManager;
class GLInterface;
class Image;
class GLImage;
class Widget;
class SoundManager;
class MusicInterface;
class AudioDevice;
class MemoryImage;
class Dialog;
class Font;
class ResourceManager;

typedef std::list<Widget*> WidgetSafeDeleteList;
typedef std::map<int, Dialog*> DialogMap;
typedef std::list<Dialog*> DialogList;
typedef std::vector<std::string> StringVector;

typedef std::map<std::string, std::string> StringStringMap;
typedef std::map<std::string, std::wstring> StringWStringMap;
typedef std::map<std::string, bool> StringBoolMap;
typedef std::map<std::string, int> StringIntMap;
typedef std::map<std::string, double> StringDoubleMap;
typedef std::map<std::string, StringVector> StringStringVectorMap;

enum
{
	CURSOR_POINTER,
	CURSOR_HAND,
	CURSOR_DRAGGING,
	CURSOR_TEXT,
	CURSOR_CIRCLE_SLASH,
	CURSOR_SIZEALL,
	CURSOR_SIZENESW,
	CURSOR_SIZENS,
	CURSOR_SIZENWSE,
	CURSOR_SIZEWE,	
	CURSOR_WAIT,
	CURSOR_NONE,
	CURSOR_CUSTOM,
	NUM_CURSORS
};

class SexyAppBase : public ButtonListener, public DialogListener
{
public:
	std::string				mProdName;	
	SexyString				mTitle;	
	
	SDL_Window*				mWindow;
	int						mPreferredX;
	int						mPreferredY;
	int						mWidth;
	int						mHeight;
	bool					mIsWindowed;

	GLInterface*			mGLInterface;
	WidgetManager*			mWidgetManager;
	ResourceManager*		mResourceManager;
	AudioDevice*			mAudioDevice;
	SoundManager*			mSoundManager;
	MusicInterface*			mMusicInterface;	

	double					mMusicVolume;
	double					mSfxVolume;
	int						mMuteCount;
	int						mAutoMuteCount;

	uchar					mAdd8BitMaxTable[512];
	DialogMap				mDialogMap;
	DialogList				mDialogList;
	SharedImageMap			mSharedImageMap;
	bool					mCleanupSharedImages;
	WidgetSafeDeleteList	mSafeDeleteList;

	bool					mShutdown;
	uint32_t					mTimeLoaded;
	uint32_t					mLastTimerTime;
	uint32_t					mLastUserInputTick;
	
	int						mFrameTime;					// milliseconds from update to update
	int						mUpdateCount;
	double					mPendingTime;				// time that has passed but was not updated yet
#ifdef PVZ_TEST_HELPER
	double					mUpdateDuration;
#endif
	uint64_t				mLastFrameCounter;

	int						mCursorNum;
	SDL_Cursor*				mCursors[NUM_CURSORS];

	bool					mMouseIn;	
	bool					mActive;
	bool					mMinimized;
	bool					mHasFocus;
	bool					mCtrlDown;
	bool					mAltDown;
	bool					mDebugKeysEnabled;

	bool					mLoadingStarted;
	bool					mLoaded;
	bool					mLoadingFailed;
	int						mNumLoadingTasks;
	int						mCompletedLoadingTasks;

	StringWStringMap		mStringProperties;
	StringBoolMap			mBoolProperties;
	StringIntMap			mIntProperties;
	StringDoubleMap			mDoubleProperties;
	StringStringVectorMap	mStringVectorProperties;

protected:	
	StringStringMap			mSettings;
	std::list<std::function<void()>> mPendingDialogResults;

	void					ProcessEvents();
	void					ProcessKeyDown(const SDL_KeyboardEvent& theEvent);
	void					ProcessMouse(int x, int y, int theButton, bool isDown);
	void					ProcessLoading();
	void					ProcessDialogResults();
	void					ProcessSafeDeleteList();	
	void					ClearKeysDown();
	void					MakeWindow();
	void					MakeCursors();
	void					EnforceCursor();
	bool					Draw();

	virtual void			UpdateFrames();

	// Called again and again until it returns true. Each call should only take some milliseconds.
	virtual bool			LoadingStep() { return true; }
	virtual void			LoadingFinished() {}

public:
	void					RehupFocus();
	SexyAppBase();
	virtual ~SexyAppBase();

	virtual void			Init();	
	virtual void			InitHook() {}
	void					RunFrame();		// call it until mShutdown is set
	virtual void			Shutdown();	
	virtual void			CloseRequestAsync() {}

	// Settings, which the original had in the registry
	virtual void			WriteSettings();
	virtual void			ReadSettings();
	bool					ReadSettingString(const std::string& theName, std::string* theString);
	bool					ReadSettingInteger(const std::string& theName, int* theValue);
	void					WriteSettingString(const std::string& theName, const std::string& theString);
	void					WriteSettingInteger(const std::string& theName, int theValue);

	void					Popup(const std::string& theString);
	void					SafeDeleteWidget(Widget* theWidget);	
	void					ClearUpdateBacklog();

	void					PlaySample(int theSoundNum);
	void					PlaySample(int theSoundNum, int thePan);

	double					GetMusicVolume();
	double					GetSfxVolume();
	bool					IsMuted();
	void					SetMusicVolume(double theVolume);
	void					SetSfxVolume(double theVolume);	
	void					Mute(bool autoMute = false);
	void					Unmute(bool autoMute = false);

	void					StartLoading();
	double					GetLoadingProgress();	

	void					CopyToClipboard(const std::string& theString);
	std::string				GetClipboard();

	void					SetCursor(int theCursorNum);
	int						GetCursor();

	GLImage*				GetImage(const std::string& theFileName);	
	SharedImageRef			GetSharedImage(const std::string& theFileName, const std::string& theVariant = "", bool* isNew = NULL);
	void					CleanSharedImages();
	GLImage*				CopyImage(Image* theImage, const Rect& theRect);
	GLImage*				CopyImage(Image* theImage);
	void					RemoveMemoryImage(MemoryImage* theMemoryImage);

	void					SwitchScreenMode(bool wantWindowed);
	virtual void			ScreenModeSwitched() {}		// also if the user left full screen without our help
	
	virtual Font*			GetDefaultFont() { return NULL; }		// a new copy, for widgets without a font of their own
	virtual Dialog*			NewDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
	virtual Dialog*			DoDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
	Dialog*					GetDialog(int theDialogId);
	void					AddDialog(int theDialogId, Dialog* theDialog);
	void					AddDialog(Dialog* theDialog);
	bool					KillDialog(int theDialogId, bool removeWidget, bool deleteWidget);
	virtual bool			KillDialog(int theDialogId);
	bool					KillDialog(Dialog* theDialog);
	int						GetDialogCount();
	virtual void			ModalOpen() {}
	virtual void			ModalClose() {}
	virtual void			DialogButtonPress(int theDialogId, int theButtonId);
	virtual void			DialogButtonDepress(int theDialogId, int theButtonId);

	virtual void			GotFocus() {}
	virtual void			LostFocus() {}
	virtual bool			DebugKeyDown(int theKey) { return false; }	

	// Properties access methods
	bool					LoadProperties(const std::string& theFileName, bool required);

	// Resource access methods
	void					LoadResourceManifest();
	virtual void			ShowResourceError(bool doExit = false);
	
	bool					GetBoolean(const std::string& theId, bool theDefault = false);	
	int						GetInteger(const std::string& theId, int theDefault = 0);
	double					GetDouble(const std::string& theId, double theDefault = 0.0);
	SexyString				GetString(const std::string& theId, const SexyString& theDefault = _S(""));
	StringVector			GetStringVector(const std::string& theId);

	void					SetBoolean(const std::string& theId, bool theValue);
	void					SetInteger(const std::string& theId, int theValue);
	void					SetDouble(const std::string& theId, double theValue);
	void					SetString(const std::string& theId, const std::wstring& theValue);
	
	// File access methods
	bool					WriteBufferToFile(const std::string& theFileName, const Buffer* theBuffer);
	bool					ReadBufferFromFile(const std::string& theFileName, Buffer* theBuffer);
	bool					WriteBytesToFile(const std::string& theFileName, const void *theData, uint32_t theDataLen);
	bool					FileExists(const std::string& theFileName);
	bool					EraseFile(const std::string& theFileName);
};

extern SexyAppBase* gSexyAppBase;

};

#endif //__SEXYAPPBASE_H__

#include "WebPage.h"
#include "../LawnApp.h"
#include "WidgetManager.h"
#include "../PakLib/PakInterface.h"
#include "../Lawn/Board.h"
#include "../Lawn/LawnCommon.h"
#include "../Lawn/System/Music.h"
#include <emscripten.h>
#include <sys/stat.h>
#include <zlib.h>

using namespace Sexy;

// All pages of a server share their storage, so the names get a prefix
EM_JS(char*, WebListFiles, (), {
	var names = [];
	try {
		for (var i = 0; i < localStorage.length; i++) {
			var key = localStorage.key(i);
			if (key.startsWith("pvz/"))
				names.push(key.slice(4));
		}
	} catch (e) {
		console.warn("No saved games: " + e.message);
	}
	return stringToNewUTF8(names.join("\n"));
});

EM_JS(char*, WebGetFile, (const char* theName), {
	return stringToNewUTF8(localStorage.getItem("pvz/" + UTF8ToString(theName)) || "");
});

EM_JS(void, WebPutFile, (const char* theName, const char* theText), {
	try {
		localStorage.setItem("pvz/" + UTF8ToString(theName), UTF8ToString(theText));
	} catch (e) {
		console.warn("Not saved: " + e.message);
	}
});

EM_JS(void, WebDeleteFile, (const char* theName), {
	try {
		localStorage.removeItem("pvz/" + UTF8ToString(theName));
	} catch (e) {
	}
});

EM_JS(void, WebRequestFullscreen, (int isFullscreen), {
	var failed = () => _WebFullscreenChanged(document.fullscreenElement ? 1 : 0);
	if (!isFullscreen)
		document.exitFullscreen && document.exitFullscreen();
	else if (document.body.requestFullscreen)
		document.body.requestFullscreen().catch(failed);
	else
		failed();
});

static const char gDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static std::string EncodeBase64(const std::string& theData)
{
	std::string aText;
	aText.reserve((theData.size() + 2) / 3 * 4);
	for (size_t i = 0; i < theData.size(); i += 3)
	{
		uint32_t aGroup = 0;
		for (size_t j = 0; j < 3; j++)
			aGroup = (aGroup << 8) | (i + j < theData.size() ? (uchar)theData[i + j] : 0);
		for (size_t j = 0; j < 4; j++)
			aText += i + j <= theData.size() ? gDigits[(aGroup >> (18 - 6 * j)) & 63] : '=';
	}
	return aText;
}

static std::string DecodeBase64(const char* theText)
{
	std::string aData;
	uint32_t aBits = 0;
	int aNumBits = 0;
	for (; *theText != 0; theText++)
	{
		const char* aDigit = strchr(gDigits, *theText);
		if (aDigit == nullptr)
			break;
		aBits = (aBits << 6) | (uint32_t)(aDigit - gDigits);
		aNumBits += 6;
		if (aNumBits >= 8)
		{
			aNumBits -= 8;
			aData += (char)(aBits >> aNumBits);
		}
	}
	return aData;
}

static bool ReadWholeFile(const std::string& theFileName, std::string& theData)
{
	FILE* aFile = fopen(theFileName.c_str(), "rb");
	if (aFile == nullptr)
		return false;

	fseek(aFile, 0, SEEK_END);
	theData.resize(ftell(aFile));
	fseek(aFile, 0, SEEK_SET);
	bool success = fread(theData.data(), 1, theData.size(), aFile) == theData.size();
	fclose(aFile);
	return success;
}

// "userdata/name", or empty if the file isn't kept
static std::string GetKeptName(const std::string& theFileName)
{
	size_t aPos = theFileName.rfind("userdata/");
	return aPos == std::string::npos ? "" : theFileName.substr(aPos);
}

void Sexy::WebRestoreFiles()
{
	std::string aFolder = GetAppDataFolder();
	mkdir((aFolder + "userdata").c_str(), 0777);

	char* aList = WebListFiles();
	std::string aNames = aList;
	free(aList);

	size_t aStart = 0;
	while (aStart < aNames.size())
	{
		size_t anEnd = min(aNames.find('\n', aStart), aNames.size());
		std::string aName = aNames.substr(aStart, anEnd - aStart);
		aStart = anEnd + 1;
		if (GetKeptName(aName) != aName || aName.find("..") != std::string::npos)
			continue;

		// The size, then the compressed data
		char* aText = WebGetFile(aName.c_str());
		std::string aPacked = DecodeBase64(aText);
		free(aText);
		uint32_t aSize = 0;
		if (aPacked.size() < sizeof(aSize))
			continue;
		memcpy(&aSize, aPacked.data(), sizeof(aSize));
		if (aSize > 16 * 1024 * 1024)
			continue;

		std::string aData(aSize, 0);
		uLongf aLength = aSize;
		if (uncompress((Bytef*)aData.data(), &aLength, (const Bytef*)aPacked.data() + sizeof(aSize), aPacked.size() - sizeof(aSize)) != Z_OK || aLength != aSize)
			continue;

		if (FILE* aFile = fopen((aFolder + aName).c_str(), "wb"))
		{
			fwrite(aData.data(), 1, aData.size(), aFile);
			fclose(aFile);
		}
	}
}

void Sexy::WebFileChanged(const std::string& theFileName)
{
	std::string aPath = ResolvePath(theFileName);
	std::string aName = GetKeptName(aPath);
	if (aName.empty())
		return;

	std::string aData;
	if (!ReadWholeFile(aPath, aData))
	{
		WebDeleteFile(aName.c_str());
		return;
	}

	uint32_t aSize = aData.size();
	uLongf aLength = compressBound(aSize);
	std::string aPacked((const char*)&aSize, sizeof(aSize));
	aPacked.resize(sizeof(aSize) + aLength);
	if (compress2((Bytef*)aPacked.data() + sizeof(aSize), &aLength, (const Bytef*)aData.data(), aSize, 4) != Z_OK)
		return;
	aPacked.resize(sizeof(aSize) + aLength);
	WebPutFile(aName.c_str(), EncodeBase64(aPacked).c_str());
}

void Sexy::WebSetFullscreen(bool isFullscreen)
{
	WebRequestFullscreen(isFullscreen);
}

extern "C"
{

EMSCRIPTEN_KEEPALIVE void WebFullscreenChanged(int isFullscreen)
{
	if (gLawnApp == nullptr || gLawnApp->mShutdown)
		return;

	gLawnApp->mIsWindowed = !isFullscreen;
	gLawnApp->ScreenModeSwitched();
	gLawnApp->mWidgetManager->MarkAllDirty();
}

// The page may not come back once it is hidden
EMSCRIPTEN_KEEPALIVE void WebPageHidden()
{
	if (gLawnApp == nullptr || gLawnApp->mShutdown || !gLawnApp->mLoaded)
		return;

	Board* aBoard = gLawnApp->mBoard;
	// After a won level the board would hand out the prize, so that has to run on normally
	if (aBoard != nullptr && aBoard->mBoardFadeOutCounter <= 0)
	{
		aBoard->TryToSaveGame();
		if (!aBoard->mPaused)
			gLawnApp->mMusic->GameMusicPause(false);
	}
	gLawnApp->WriteCurrentUserConfig();
	gLawnApp->WriteSettings();
}

EMSCRIPTEN_KEEPALIVE void WebPageShown()
{
	if (gLawnApp == nullptr || gLawnApp->mShutdown || gLawnApp->mBoard == nullptr || gLawnApp->mPlayerInfo == nullptr)
		return;

	// The level goes on, as after "Continue" in the menu
	gLawnApp->EraseFile(GetSavedGameName(gLawnApp->mGameMode, gLawnApp->mPlayerInfo->mId));
}

}

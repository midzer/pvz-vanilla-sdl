#include <unistd.h>
#include "LawnApp.h"
#include "Resources.h"
#include "Sexy.TodLib/TodStringFile.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include "SexyAppFramework/WebPage.h"
#endif

using namespace Sexy;

bool (*gAppCloseRequest)();				//[0x69E6A0]
bool (*gAppHasUsedCheatKeys)();			//[0x69E6A4]
SexyString (*gGetCurrentLevelName)();

// Goes to the folder with the assets. The settings and saves end up next to it, in "userdata"
static bool FindAssets()
{
	std::vector<std::string> aFolders = { "", "../" };
	if (char* aBasePath = SDL_GetBasePath())
	{
		aFolders.push_back(aBasePath);
		aFolders.push_back(std::string(aBasePath) + "../");
		SDL_free(aBasePath);
	}

	for (const std::string& aFolder : aFolders)
	{
		if (access((aFolder + "res/properties/resources.xml").c_str(), F_OK) != 0)
			continue;

		char* aPath = realpath(aFolder.empty() ? "." : aFolder.c_str(), nullptr);
		SetAppDataFolder(aPath);
		free(aPath);
		return chdir((aFolder + "res").c_str()) == 0;
	}
	return false;
}

static void RunFrame()
{
#ifdef __EMSCRIPTEN__
	if (gLawnApp->mShutdown)
	{
		emscripten_cancel_main_loop();
		gLawnApp->Shutdown();
		delete gLawnApp;
		emscripten_force_exit(0);
		return;
	}
#endif
	gLawnApp->RunFrame();
}

//0x44E8F0
int main(int, char**)
{
	if (!FindAssets())
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Plants vs. Zombies", "The game files were not found. They belong into a folder named \"res\".", nullptr);
		return 1;
	}

#ifdef __EMSCRIPTEN__
	WebRestoreFiles();
#endif

	TodStringListSetColors(gLawnStringFormats, gLawnStringFormatCount);
	gGetCurrentLevelName = LawnGetCurrentLevelName;
	gAppCloseRequest = LawnGetCloseRequest;
	gAppHasUsedCheatKeys = LawnHasUsedCheatKeys;

	gLawnApp = new LawnApp();
	gLawnApp->Init();

#ifdef __EMSCRIPTEN__
	emscripten_set_main_loop(RunFrame, 0, false);
#else
	while (!gLawnApp->mShutdown)
		RunFrame();

	gLawnApp->Shutdown();
	delete gLawnApp;
#endif
	return 0;
}

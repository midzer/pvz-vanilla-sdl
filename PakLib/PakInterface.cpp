#include "PakInterface.h"

#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <unistd.h>
#include <unordered_map>

typedef std::unordered_map<std::string, std::string> NameMap;

static std::string ToLower(std::string theString)
{
	std::transform(theString.begin(), theString.end(), theString.begin(), [](unsigned char c) { return (char)tolower(c); });
	return theString;
}

// Maps the lower case names in a directory to the real ones. The game data does not change, so each directory is read once.
static const NameMap& GetDirListing(const std::string& theDir)
{
	static std::unordered_map<std::string, NameMap> aListings;

	auto anItr = aListings.find(theDir);
	if (anItr != aListings.end())
		return anItr->second;

	NameMap& aListing = aListings[theDir];
	if (DIR* aDir = opendir(theDir.empty() ? "." : theDir.c_str()))
	{
		while (dirent* anEntry = readdir(aDir))
			aListing[ToLower(anEntry->d_name)] = anEntry->d_name;
		closedir(aDir);
	}
	return aListing;
}

// Finds the real name of a file. The game asks for many files that don't exist, and asking the system each time is slow in the browser.
// Absolute paths (the settings and saves) can change and are used as they are.
static bool FindPath(const std::string& thePath, std::string& theResult)
{
	theResult = thePath;
	std::replace(theResult.begin(), theResult.end(), '\\', '/');
	if (theResult.empty() || theResult[0] == '/')
		return true;

	std::string aResult;
	size_t aPos = 0;
	while (aPos < theResult.length())
	{
		size_t anEnd = std::min(theResult.find('/', aPos), theResult.length());
		std::string aName = theResult.substr(aPos, anEnd - aPos);
		if (!aName.empty())
		{
			if (aName != "." && aName != "..")
			{
				const NameMap& aListing = GetDirListing(aResult);
				auto anItr = aListing.find(ToLower(aName));
				if (anItr == aListing.end())
					return false;
				aName = anItr->second;
			}
			aResult += aName;
			if (anEnd < theResult.length())
				aResult += '/';
		}
		aPos = anEnd + 1;
	}
	theResult = aResult;
	return true;
}

std::string ResolvePath(const std::string& thePath)
{
	std::string aResult;
	FindPath(thePath, aResult);
	return aResult;
}

FILE* p_fopen(const char* theFileName, const char* theAccess)
{
	std::string aPath;
	if (!FindPath(theFileName, aPath) && theAccess[0] == 'r')
		return nullptr;
	return fopen(aPath.c_str(), theAccess);
}

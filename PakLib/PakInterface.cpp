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

std::string ResolvePath(const std::string& thePath)
{
	std::string aPath = thePath;
	std::replace(aPath.begin(), aPath.end(), '\\', '/');
	if (aPath.empty() || access(aPath.c_str(), F_OK) == 0)
		return aPath;

	std::string aResult = aPath[0] == '/' ? "/" : "";
	size_t aPos = aResult.length();
	while (aPos < aPath.length())
	{
		size_t anEnd = std::min(aPath.find('/', aPos), aPath.length());
		std::string aName = aPath.substr(aPos, anEnd - aPos);
		if (!aName.empty())
		{
			if (aName != "." && aName != "..")
			{
				const NameMap& aListing = GetDirListing(aResult);
				auto anItr = aListing.find(ToLower(aName));
				if (anItr == aListing.end())
					return aPath;
				aName = anItr->second;
			}
			aResult += aName;
		}
		if (anEnd < aPath.length())
			aResult += '/';
		aPos = anEnd + 1;
	}
	return aResult;
}

FILE* p_fopen(const char* theFileName, const char* theAccess)
{
	return fopen(ResolvePath(theFileName).c_str(), theAccess);
}

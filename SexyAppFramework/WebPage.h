#ifndef __WEBPAGE_H__
#define __WEBPAGE_H__

#include <string>

namespace Sexy
{

// Puts the files that the browser has kept back into "userdata"
void WebRestoreFiles();
// Has to be called after a file was written or deleted. Files in "userdata" are kept in localStorage
void WebFileChanged(const std::string& theFileName);
// The page calls back if it worked
void WebSetFullscreen(bool isFullscreen);

}

#endif //__WEBPAGE_H__

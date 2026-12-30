#ifndef __PAKINTERFACE_H__
#define __PAKINTERFACE_H__

#include <cstdio>
#include <string>

// All game files are opened through these functions. They accept the Windows style paths used
// throughout the game and its data files: backslashes, and names in any letter case.

typedef FILE PFILE;

// Returns the path of the file as it is spelled on disk, or the path with plain slashes if there is no such file.
std::string				ResolvePath(const std::string& thePath);

FILE*					p_fopen(const char* theFileName, const char* theAccess);

inline int				p_fclose(FILE* theFile) { return fclose(theFile); }
inline int				p_fseek(FILE* theFile, long theOffset, int theOrigin) { return fseek(theFile, theOffset, theOrigin); }
inline int				p_ftell(FILE* theFile) { return (int)ftell(theFile); }
inline size_t			p_fread(void* thePtr, size_t theSize, size_t theCount, FILE* theFile) { return fread(thePtr, theSize, theCount, theFile); }
inline size_t			p_fwrite(const void* thePtr, size_t theSize, size_t theCount, FILE* theFile) { return fwrite(thePtr, theSize, theCount, theFile); }
inline int				p_fgetc(FILE* theFile) { return fgetc(theFile); }
inline int				p_ungetc(int theChar, FILE* theFile) { return ungetc(theChar, theFile); }
inline char*			p_fgets(char* thePtr, int theSize, FILE* theFile) { return fgets(thePtr, theSize, theFile); }
inline int				p_feof(FILE* theFile) { return feof(theFile); }

#endif

#ifndef __IMAGELIB_H__
#define __IMAGELIB_H__

#include <cstdint>
#include <string>

namespace ImageLib
{

class Image
{
public:
	int						mWidth;
	int						mHeight;
	uint32_t*				mBits;		// 0xAARRGGBB

public:
	Image();
	Image(int theWidth, int theHeight);
	virtual ~Image();
	Image(const Image&) = delete;
	Image& operator=(const Image&) = delete;

	int						GetWidth() { return mWidth; }
	int						GetHeight() { return mHeight; }
	uint32_t*				GetBits() { return mBits; }
};

bool WritePNGImage(const std::string& theFileName, Image* theImage);
extern int gAlphaComposeColor;
extern bool gAutoLoadAlpha;

Image* GetImage(const std::string& theFileName, bool lookForAlphaImage = true);

}

#endif //__IMAGELIB_H__

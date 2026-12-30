#include "ImageLib.h"
#include "../PakLib/PakInterface.h"

#include <algorithm>
#include <csetjmp>
#include <cstdio>
#include <cstring>
#include <jpeglib.h>
#include <memory>
#include <png.h>
#include <strings.h>
#include <vector>

using namespace ImageLib;

int ImageLib::gAlphaComposeColor = 0xFFFFFF;
bool ImageLib::gAutoLoadAlpha = true;

Image::Image()
{
	mWidth = 0;
	mHeight = 0;
	mBits = nullptr;
}

Image::Image(int theWidth, int theHeight)
{
	mWidth = theWidth;
	mHeight = theHeight;
	mBits = new uint32_t[(size_t)theWidth * theHeight]();
}

Image::~Image()
{
	delete[] mBits;
}

typedef std::vector<unsigned char> FileData;

static bool ReadFile(const std::string& theFileName, FileData& theData)
{
	FILE* aFile = p_fopen(theFileName.c_str(), "rb");
	if (aFile == nullptr)
		return false;

	fseek(aFile, 0, SEEK_END);
	long aSize = ftell(aFile);
	fseek(aFile, 0, SEEK_SET);
	theData.resize(aSize > 0 ? aSize : 0);
	bool success = aSize > 0 && fread(theData.data(), 1, aSize, aFile) == (size_t)aSize;
	fclose(aFile);
	return success;
}

//////////////////////////////////////////////////////////////////////////
// PNG

static Image* DecodePNG(const FileData& theData)
{
	png_image aPng;
	memset(&aPng, 0, sizeof(aPng));
	aPng.version = PNG_IMAGE_VERSION;
	if (!png_image_begin_read_from_memory(&aPng, theData.data(), theData.size()))
		return nullptr;

	aPng.format = PNG_FORMAT_BGRA;
	Image* anImage = new Image(aPng.width, aPng.height);
	if (!png_image_finish_read(&aPng, nullptr, anImage->mBits, 0, nullptr))
	{
		png_image_free(&aPng);
		delete anImage;
		return nullptr;
	}
	return anImage;
}

bool ImageLib::WritePNGImage(const std::string& theFileName, Image* theImage)
{
	png_image aPng;
	memset(&aPng, 0, sizeof(aPng));
	aPng.version = PNG_IMAGE_VERSION;
	aPng.width = theImage->mWidth;
	aPng.height = theImage->mHeight;
	aPng.format = PNG_FORMAT_BGRA;
	return png_image_write_to_file(&aPng, ResolvePath(theFileName).c_str(), 0, theImage->mBits, 0, nullptr) != 0;
}

//////////////////////////////////////////////////////////////////////////
// JPEG

struct JpegError
{
	jpeg_error_mgr			mPub;
	jmp_buf					mJump;
};

static void JpegErrorExit(j_common_ptr theInfo)
{
	longjmp(((JpegError*)theInfo->err)->mJump, 1);
}

static Image* DecodeJPEG(const FileData& theData)
{
	jpeg_decompress_struct anInfo;
	JpegError anError;
	Image* volatile anImage = nullptr;

	anInfo.err = jpeg_std_error(&anError.mPub);
	anError.mPub.error_exit = JpegErrorExit;
	if (setjmp(anError.mJump))
	{
		jpeg_destroy_decompress(&anInfo);
		delete anImage;
		return nullptr;
	}

	jpeg_create_decompress(&anInfo);
	jpeg_mem_src(&anInfo, theData.data(), theData.size());
	jpeg_read_header(&anInfo, TRUE);
#ifdef JCS_EXTENSIONS
	anInfo.out_color_space = JCS_EXT_BGRX;
#else
	anInfo.out_color_space = JCS_RGB;
#endif
	jpeg_start_decompress(&anInfo);

	int aWidth = anInfo.output_width;
	anImage = new Image(aWidth, anInfo.output_height);
	while (anInfo.output_scanline < anInfo.output_height)
	{
		uint32_t* aRow = anImage->mBits + (size_t)anInfo.output_scanline * aWidth;
#ifdef JCS_EXTENSIONS
		JSAMPROW aLine = (JSAMPROW)aRow;
		jpeg_read_scanlines(&anInfo, &aLine, 1);
		for (int x = 0; x < aWidth; x++)
			aRow[x] |= 0xFF000000;
#else
		// Decode into the end of the row and expand from the front: the write position never passes the read position.
		unsigned char* aSrc = (unsigned char*)aRow + aWidth;
		JSAMPROW aLine = aSrc;
		jpeg_read_scanlines(&anInfo, &aLine, 1);
		for (int x = 0; x < aWidth; x++, aSrc += 3)
			aRow[x] = 0xFF000000 | (aSrc[0] << 16) | (aSrc[1] << 8) | aSrc[2];
#endif
	}

	jpeg_finish_decompress(&anInfo);
	jpeg_destroy_decompress(&anInfo);
	return anImage;
}

//////////////////////////////////////////////////////////////////////////
// GIF: the first frame only

namespace
{
class GifReader
{
	const FileData&			mData;
	size_t					mPos = 0;

public:
	GifReader(const FileData& theData) : mData(theData) {}

	bool					AtEnd() const { return mPos >= mData.size(); }
	int						Byte() { return mPos < mData.size() ? mData[mPos++] : 0; }
	int						Word() { int aLow = Byte(); return aLow | (Byte() << 8); }

	void Palette(uint32_t* theColors, int theCount)
	{
		for (int i = 0; i < theCount; i++)
		{
			int r = Byte(), g = Byte(), b = Byte();
			theColors[i] = 0xFF000000 | (r << 16) | (g << 8) | b;
		}
	}

	// Appends all sub-blocks up to the terminating empty one
	FileData Blocks()
	{
		FileData aResult;
		while (int aCount = Byte())
			for (; aCount > 0; aCount--)
				aResult.push_back(Byte());
		return aResult;
	}
};
}

static std::vector<unsigned char> DecodeLZW(const FileData& theData, int theMinCodeSize, size_t theNumPixels)
{
	std::vector<unsigned char> aPixels;
	aPixels.reserve(theNumPixels);
	if (theMinCodeSize < 1 || theMinCodeSize > 8)
		return aPixels;

	const int CLEAR = 1 << theMinCodeSize;
	short aPrefix[4096];
	unsigned char aSuffix[4096];
	for (int i = 0; i < CLEAR; i++)
		aSuffix[i] = i;

	int aCodeSize = theMinCodeSize + 1;
	int aNext = CLEAR + 2;
	int anOldCode = -1;
	int aFirst = 0;
	unsigned int aBuffer = 0;
	int aNumBits = 0;
	unsigned char aStack[4097];

	for (size_t aPos = 0; aPixels.size() < theNumPixels;)
	{
		while (aNumBits < aCodeSize && aPos < theData.size())
		{
			aBuffer |= (unsigned int)theData[aPos++] << aNumBits;
			aNumBits += 8;
		}
		if (aNumBits < aCodeSize)
			break;

		int aCode = aBuffer & ((1 << aCodeSize) - 1);
		aBuffer >>= aCodeSize;
		aNumBits -= aCodeSize;

		if (aCode == CLEAR)
		{
			aCodeSize = theMinCodeSize + 1;
			aNext = CLEAR + 2;
			anOldCode = -1;
			continue;
		}
		if (aCode == CLEAR + 1 || aCode > aNext || (anOldCode == -1 && aCode >= CLEAR))
			break;

		int aStackSize = 0;
		int aWalk = aCode;
		if (aCode == aNext)
		{
			aStack[aStackSize++] = aFirst;
			aWalk = anOldCode;
		}
		while (aWalk >= CLEAR)
		{
			aStack[aStackSize++] = aSuffix[aWalk];
			aWalk = aPrefix[aWalk];
		}
		aFirst = aSuffix[aWalk];
		aStack[aStackSize++] = aFirst;
		while (aStackSize > 0 && aPixels.size() < theNumPixels)
			aPixels.push_back(aStack[--aStackSize]);

		if (anOldCode != -1 && aNext < 4096)
		{
			aPrefix[aNext] = anOldCode;
			aSuffix[aNext] = aFirst;
			aNext++;
			if (aNext == (1 << aCodeSize) && aNext < 4096)
				aCodeSize++;
		}
		anOldCode = aCode;
	}
	return aPixels;
}

static Image* DecodeGIF(const FileData& theData)
{
	if (theData.size() < 13 || memcmp(theData.data(), "GIF8", 4) != 0)
		return nullptr;

	GifReader aReader(theData);
	for (int i = 0; i < 10; i++)
		aReader.Byte();		// signature and screen size

	uint32_t aColors[256] = {};
	int aTransparent = -1;
	int aFlags = aReader.Byte();
	aReader.Word();
	if (aFlags & 0x80)
		aReader.Palette(aColors, 2 << (aFlags & 7));

	while (!aReader.AtEnd())
	{
		int aBlock = aReader.Byte();
		if (aBlock == ';')
			break;

		if (aBlock == '!')
		{
			int aType = aReader.Byte();
			FileData anExtension = aReader.Blocks();
			if (aType == 0xF9 && anExtension.size() >= 4 && (anExtension[0] & 1))
				aTransparent = anExtension[3];
		}
		else if (aBlock == ',')
		{
			aReader.Word();
			aReader.Word();
			int aWidth = aReader.Word();
			int aHeight = aReader.Word();
			aFlags = aReader.Byte();
			if (aFlags & 0x80)
				aReader.Palette(aColors, 2 << (aFlags & 7));
			if (aTransparent >= 0)
				aColors[aTransparent] = 0;

			int aMinCodeSize = aReader.Byte();
			std::vector<unsigned char> aPixels = DecodeLZW(aReader.Blocks(), aMinCodeSize, (size_t)aWidth * aHeight);
			aPixels.resize((size_t)aWidth * aHeight);

			Image* anImage = new Image(aWidth, aHeight);
			const unsigned char* aSrc = aPixels.data();
			const bool isInterlaced = (aFlags & 0x40) != 0;
			static const int START[4] = { 0, 4, 2, 1 };
			static const int STEP[4] = { 8, 8, 4, 2 };
			for (int aPass = 0; aPass < (isInterlaced ? 4 : 1); aPass++)
			{
				for (int y = isInterlaced ? START[aPass] : 0; y < aHeight; y += isInterlaced ? STEP[aPass] : 1)
				{
					uint32_t* aRow = anImage->mBits + (size_t)y * aWidth;
					for (int x = 0; x < aWidth; x++)
						aRow[x] = aColors[*aSrc++];
				}
			}
			return anImage;
		}
	}
	return nullptr;
}

//////////////////////////////////////////////////////////////////////////

static Image* LoadPlainImage(const std::string& theFileName, const std::string& theExt)
{
	static const struct { const char* mExt; Image* (*mDecode)(const FileData&); } FORMATS[] =
	{
		{ ".jpg", DecodeJPEG }, { ".png", DecodePNG }, { ".gif", DecodeGIF }
	};

	for (const auto& aFormat : FORMATS)
	{
		if (!theExt.empty() && strcasecmp(theExt.c_str(), aFormat.mExt) != 0)
			continue;

		FileData aData;
		if (ReadFile(theFileName + aFormat.mExt, aData))
			if (Image* anImage = aFormat.mDecode(aData))
				return anImage;
	}
	return nullptr;
}

Image* ImageLib::GetImage(const std::string& theFilename, bool lookForAlphaImage)
{
	size_t aSlashPos = theFilename.find_last_of("\\/");
	size_t aNamePos = aSlashPos == std::string::npos ? 0 : aSlashPos + 1;
	size_t aDotPos = theFilename.rfind('.');
	bool hasExt = aDotPos != std::string::npos && aDotPos >= aNamePos;

	Image* anImage = hasExt ? LoadPlainImage(theFilename.substr(0, aDotPos), theFilename.substr(aDotPos)) :
		LoadPlainImage(theFilename, "");

	if (!lookForAlphaImage || !gAutoLoadAlpha)
		return anImage;

	// The alpha channel can be a separate image, _ImageName or ImageName_
	std::unique_ptr<Image> anAlphaImage(GetImage(theFilename.substr(0, aNamePos) + "_" + theFilename.substr(aNamePos), false));
	if (anAlphaImage == nullptr)
		anAlphaImage.reset(GetImage(theFilename + "_", false));
	if (anAlphaImage == nullptr)
		return anImage;

	size_t aSize = (size_t)anAlphaImage->mWidth * anAlphaImage->mHeight;
	const uint32_t* anAlpha = anAlphaImage->mBits;
	if (anImage == nullptr)
	{
		for (size_t i = 0; i < aSize; i++)
			anAlphaImage->mBits[i] = gAlphaComposeColor | (anAlpha[i] << 24);
		return anAlphaImage.release();
	}

	if (anImage->mWidth == anAlphaImage->mWidth && anImage->mHeight == anAlphaImage->mHeight)
	{
		for (size_t i = 0; i < aSize; i++)
			anImage->mBits[i] = (anImage->mBits[i] & 0x00FFFFFF) | (anAlpha[i] << 24);
	}
	return anImage;
}

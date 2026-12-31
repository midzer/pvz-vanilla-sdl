#include "GLInterface.h"
#include "Debug.h"
#include "GLImage.h"
#include "Graphics.h"
#include "SexyAppBase.h"
#include "../ImageLib/ImageLib.h"

#include <GLES2/gl2.h>

using namespace Sexy;

static const int MAX_BATCH_VERTICES = 65536;	// limit of the 16 bit indices

static const int SHARED_PAGE_SIZE = 2048;
static const int MAX_SHARED_SIZE = 512;			// larger images get a texture of their own
static const int MAX_SHARED_AREA = 512 * 256;
static const int TILE = 32;						// large images are cut into tiles, see FindParts

namespace Sexy
{
// A texture. Small images share one, so that they can be drawn together
struct TexturePage
{
	GLuint					mTexture;
	bool					mShared;
	bool					mLinear;
	bool					mWrap;
	int						mNumImages;
	int						mBatchSerial;		// last batch that uses this page
	std::vector<Point>		mSkyline;			// the used part: from mX to the next one's mX it goes down to mY
};

// The place of an image
struct TextureData
{
	struct Part
	{
		Rect				mRect;
		bool				mOpaque;
	};

	TexturePage*			mPage;
	int						mX, mY;
	int						mWidth, mHeight;
	float					mScaleX, mScaleY;	// from pixels to texture coordinates
	int						mBitsChangedCount;
	int						mBatchSerial;		// last batch that uses this image
	Rect					mBounds;			// everything outside is transparent
	std::vector<Part>		mParts;				// what has to be drawn of a large image, empty if it's all of mBounds
};
}

static const char VERTEX_SHADER[] =
	"attribute vec2 aPosition;\n"
	"attribute vec2 aTexCoord;\n"
	"attribute vec4 aColor;\n"
	"uniform vec2 uScale;\n"
	"varying vec2 vTexCoord;\n"
	"varying vec4 vColor;\n"
	"void main()\n"
	"{\n"
	"	gl_Position = vec4((aPosition.x + 0.5) * uScale.x - 1.0, 1.0 - (aPosition.y + 0.5) * uScale.y, 0.0, 1.0);\n"
	"	vTexCoord = aTexCoord;\n"
	"	vColor = aColor.bgra;\n"	// the colours are in the byte order of the game's 0xAARRGGBB values
	"}\n";

#define FRAGMENT_HEADER \
	"#ifdef GL_FRAGMENT_PRECISION_HIGH\n" \
	"precision highp float;\n" \
	"#else\n" \
	"precision mediump float;\n" \
	"#endif\n" \
	"varying vec2 vTexCoord;\n" \
	"varying vec4 vColor;\n" \
	"uniform sampler2D uTexture;\n"

static const char FRAGMENT_SHADER[] = FRAGMENT_HEADER
	"void main() { gl_FragColor = texture2D(uTexture, vTexCoord).bgra * vColor; }\n";

static const char PRESENT_SHADER[] = FRAGMENT_HEADER
	"void main() { gl_FragColor = vec4(texture2D(uTexture, vTexCoord).rgb, 1.0); }\n";

enum { ATTRIB_POSITION, ATTRIB_TEXCOORD, ATTRIB_COLOR };

static GLuint CompileShader(GLenum theType, const char* theSource)
{
	GLuint aShader = glCreateShader(theType);
	glShaderSource(aShader, 1, &theSource, NULL);
	glCompileShader(aShader);

	GLint aStatus = 0;
	glGetShaderiv(aShader, GL_COMPILE_STATUS, &aStatus);
	if (!aStatus)
	{
		char aLog[1024] = "";
		glGetShaderInfoLog(aShader, sizeof(aLog), NULL, aLog);
		SDL_Log("Shader error: %s", aLog);
	}
	return aShader;
}

static GLuint CreateProgram(const char* theFragmentShader)
{
	GLuint aVertexShader = CompileShader(GL_VERTEX_SHADER, VERTEX_SHADER);
	GLuint aFragmentShader = CompileShader(GL_FRAGMENT_SHADER, theFragmentShader);
	GLuint aProgram = glCreateProgram();
	glAttachShader(aProgram, aVertexShader);
	glAttachShader(aProgram, aFragmentShader);
	glBindAttribLocation(aProgram, ATTRIB_POSITION, "aPosition");
	glBindAttribLocation(aProgram, ATTRIB_TEXCOORD, "aTexCoord");
	glBindAttribLocation(aProgram, ATTRIB_COLOR, "aColor");
	glLinkProgram(aProgram);
	glDeleteShader(aVertexShader);
	glDeleteShader(aFragmentShader);

	GLint aStatus = 0;
	glGetProgramiv(aProgram, GL_LINK_STATUS, &aStatus);
	if (!aStatus)
	{
		glDeleteProgram(aProgram);
		return 0;
	}
	glUseProgram(aProgram);
	glUniform1i(glGetUniformLocation(aProgram, "uTexture"), 0);
	return aProgram;
}

static TexturePage* CreatePage(int theWidth, int theHeight, const void* theBits, bool isShared)
{
	TexturePage* aPage = new TexturePage();
	aPage->mShared = isShared;
	aPage->mLinear = true;
	aPage->mWrap = false;
	aPage->mNumImages = 0;
	aPage->mBatchSerial = -1;
	aPage->mSkyline.push_back(Point(0, 0));

	glGenTextures(1, &aPage->mTexture);
	glBindTexture(GL_TEXTURE_2D, aPage->mTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, theWidth, theHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, theBits);
	return aPage;
}

static void DeletePage(TexturePage* thePage)
{
	glDeleteTextures(1, &thePage->mTexture);
	delete thePage;
}

// Finds the highest free place in a shared page
static bool FindPlace(TexturePage* thePage, int theWidth, int theHeight, int& theX, int& theY)
{
	std::vector<Point>& aLine = thePage->mSkyline;
	int aBest = -1, aBestY = SHARED_PAGE_SIZE;
	for (size_t i = 0; i < aLine.size() && aLine[i].mX + theWidth <= SHARED_PAGE_SIZE; i++)
	{
		int aTop = 0;
		for (size_t j = i; j < aLine.size() && aLine[j].mX < aLine[i].mX + theWidth; j++)
			aTop = max(aTop, aLine[j].mY);
		if (aTop + theHeight <= SHARED_PAGE_SIZE && aTop < aBestY)
		{
			aBest = (int)i;
			aBestY = aTop;
		}
	}
	if (aBest == -1)
		return false;

	theX = aLine[aBest].mX;
	theY = aBestY;
	int anEnd = theX + theWidth;
	size_t aNext = aBest;
	int aLastY = 0;
	while (aNext < aLine.size() && aLine[aNext].mX < anEnd)
		aLastY = aLine[aNext++].mY;
	bool hasRest = anEnd < SHARED_PAGE_SIZE && (aNext == aLine.size() || aLine[aNext].mX > anEnd);
	aLine.erase(aLine.begin() + aBest, aLine.begin() + aNext);
	if (hasRest)
		aLine.insert(aLine.begin() + aBest, Point(anEnd, aLastY));
	aLine.insert(aLine.begin() + aBest, Point(theX, theY + theHeight));
	return true;
}

// The game screen is slow to fill on old graphics cards, and large images are often mostly empty.
// So this finds out what has to be drawn at all, and what doesn't need blending.
static void FindParts(TextureData* theData, const uint32_t* theBits)
{
	const int aWidth = theData->mWidth, aHeight = theData->mHeight;
	theData->mParts.clear();

	int aLeft = aWidth, aTop = aHeight, aRight = 0, aBottom = 0;
	for (int y = 0; y < aHeight; y++)
	{
		const uint32_t* aRow = theBits + y * aWidth;
		int x1 = 0;
		while (x1 < aWidth && (aRow[x1] >> 24) == 0)
			x1++;
		if (x1 == aWidth)
			continue;
		int x2 = aWidth;
		while ((aRow[x2 - 1] >> 24) == 0)
			x2--;
		aLeft = min(aLeft, x1);
		aRight = max(aRight, x2);
		aTop = min(aTop, y);
		aBottom = y + 1;
	}
	if (aRight == 0)
	{
		theData->mBounds = Rect(0, 0, 0, 0);
		return;
	}
	// The filter mixes neighbours
	aLeft = max(aLeft - 1, 0);
	aTop = max(aTop - 1, 0);
	aRight = min(aRight + 1, aWidth);
	aBottom = min(aBottom + 1, aHeight);
	theData->mBounds = Rect(aLeft, aTop, aRight - aLeft, aBottom - aTop);
	// Switching costs more than it saves for the small ones
	if (theData->mPage->mShared)
		return;

	enum { EMPTY, MIXED, OPAQUE };
	int aCols = (aWidth + TILE - 1) / TILE, aRows = (aHeight + TILE - 1) / TILE;
	std::vector<uint8_t> aTiles(aCols * aRows);
	bool isUniform = true;
	for (int aRow = 0; aRow < aRows; aRow++)
		for (int aCol = 0; aCol < aCols; aCol++)
		{
			uint32_t anAnd = 0xFF000000, anOr = 0;
			int x1 = max(aCol * TILE - 1, 0), x2 = min((aCol + 1) * TILE + 1, aWidth);
			for (int y = max(aRow * TILE - 1, 0); y < min((aRow + 1) * TILE + 1, aHeight); y++)
				for (int x = x1; x < x2; x++)
				{
					anAnd &= theBits[y * aWidth + x];
					anOr |= theBits[y * aWidth + x];
				}
			uint8_t aTile = (anOr >> 24) == 0 ? EMPTY : (anAnd == 0xFF000000 ? OPAQUE : MIXED);
			aTiles[aRow * aCols + aCol] = aTile;
			isUniform = isUniform && aTile == aTiles[0];
		}
	if (isUniform && aTiles[0] == MIXED)
		return;

	// Largest rectangles of the same kind, opaque ones first
	for (int aKind = OPAQUE; aKind > EMPTY; aKind--)
		for (int aRow = 0; aRow < aRows; aRow++)
			for (int aCol = 0; aCol < aCols; aCol++)
			{
				if (aTiles[aRow * aCols + aCol] != aKind)
					continue;

				int anEndCol = aCol + 1;
				while (anEndCol < aCols && aTiles[aRow * aCols + anEndCol] == aKind)
					anEndCol++;
				int anEndRow = aRow + 1;
				while (anEndRow < aRows && std::all_of(&aTiles[anEndRow * aCols + aCol], &aTiles[anEndRow * aCols + anEndCol], [&](uint8_t aTile) { return aTile == aKind; }))
					anEndRow++;
				for (int y = aRow; y < anEndRow; y++)
					std::fill(&aTiles[y * aCols + aCol], &aTiles[y * aCols + anEndCol], (uint8_t)EMPTY);

				Rect aRect(aCol * TILE, aRow * TILE, (anEndCol - aCol) * TILE, (anEndRow - aRow) * TILE);
				theData->mParts.push_back({ aRect.Intersection(theData->mBounds), aKind == OPAQUE });
			}
}

// Colours are multiplied with their alpha value beforehand. This way the filter doesn't bring in the colour of transparent pixels,
// and additive drawing only differs by an alpha value of 0
static inline uint32_t Premultiply(uint32_t theColor)
{
	uint32_t anAlpha = theColor >> 24;
	uint32_t anRB = (theColor & 0xFF00FF) * anAlpha + 0x800080;
	uint32_t aG = (theColor & 0x00FF00) * anAlpha + 0x008000;
	anRB = ((anRB + ((anRB >> 8) & 0xFF00FF)) >> 8) & 0xFF00FF;
	aG = ((aG + ((aG >> 8) & 0x00FF00)) >> 8) & 0x00FF00;
	return (theColor & 0xFF000000) | anRB | aG;
}

static inline uint32_t PackColor(uint32_t theColor, int theDrawMode)
{
	theColor = Premultiply(theColor);
	return theDrawMode == Graphics::DRAWMODE_NORMAL ? theColor : theColor & 0xFFFFFF;
}

static inline uint32_t PackColor(const Color& theColor, int theDrawMode)
{
	return PackColor(((uint32_t)(theColor.mAlpha & 0xFF) << 24) | ((theColor.mRed & 0xFF) << 16) | ((theColor.mGreen & 0xFF) << 8) | (theColor.mBlue & 0xFF), theDrawMode);
}

GLInterface::GLInterface(SexyAppBase* theApp)
{
	mApp = theApp;
	mWindow = NULL;
	mContext = NULL;
	mWidth = theApp->mWidth;
	mHeight = theApp->mHeight;
	mNumDrawCalls = 0;
	mNumVertices = 0;
	mBatchSerial = 0;
	mWrap = false;
	mWhiteTexture = NULL;
	mProgram = 0;
	mPresentProgram = 0;
	mPresentScale = -1;
	mVertexBuffer = 0;
	mIndexBuffer = 0;
	mScreenFramebuffer = 0;
	mScreenTexture = 0;
	mFrameBegun = false;
	mDirect = true;
	mCurFrameDrawCalls = 0;
	mCurFrameVertices = 0;
	mPresentRect = Rect(0, 0, mWidth, mHeight);

	mScreenImage = new GLImage(this);
	mScreenImage->mWidth = mWidth;
	mScreenImage->mHeight = mHeight;
	mScreenImage->SetImageMode(false, false);
}

GLInterface::~GLInterface()
{
	Cleanup();
	delete mScreenImage;
}

bool GLInterface::Init(SDL_Window* theWindow)
{
	mWindow = theWindow;
	mContext = SDL_GL_CreateContext(theWindow);
	if (mContext == NULL)
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenGL", SDL_GetError(), theWindow);
		return false;
	}

	mProgram = CreateProgram(FRAGMENT_SHADER);
	mPresentProgram = CreateProgram(PRESENT_SHADER);
	if (mProgram == 0 || mPresentProgram == 0)
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenGL", "The shaders could not be compiled.", theWindow);
		return false;
	}
	mPresentScale = glGetUniformLocation(mPresentProgram, "uScale");
	glUseProgram(mProgram);
	glUniform2f(glGetUniformLocation(mProgram, "uScale"), 2.0f / mWidth, 2.0f / mHeight);

	glGenBuffers(1, &mVertexBuffer);
	glGenBuffers(1, &mIndexBuffer);
	glBindBuffer(GL_ARRAY_BUFFER, mVertexBuffer);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mIndexBuffer);
	glEnableVertexAttribArray(ATTRIB_POSITION);
	glEnableVertexAttribArray(ATTRIB_TEXCOORD);
	glEnableVertexAttribArray(ATTRIB_COLOR);
	glVertexAttribPointer(ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, sizeof(GLVertex), (void*)offsetof(GLVertex, x));
	glVertexAttribPointer(ATTRIB_TEXCOORD, 2, GL_FLOAT, GL_FALSE, sizeof(GLVertex), (void*)offsetof(GLVertex, u));
	glVertexAttribPointer(ATTRIB_COLOR, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(GLVertex), (void*)offsetof(GLVertex, color));

	const uint32_t aWhite = 0xFFFFFFFF;
	mWhiteTexture = new TextureData();
	mWhiteTexture->mPage = CreatePage(1, 1, &aWhite, false);
	mWhiteTexture->mBatchSerial = -1;

	mVertices.reserve(MAX_BATCH_VERTICES);
	mIndices.reserve(MAX_BATCH_VERTICES * 3 / 2);
	return true;
}

void GLInterface::Cleanup()
{
	if (mContext == NULL)
		return;

	mVertices.clear();
	mIndices.clear();
	mDrawCalls.clear();

	for (MemoryImage* anImage : mImageSet)
	{
		DeleteTexture((TextureData*)anImage->mD3DData);
		anImage->mD3DData = NULL;
	}
	mImageSet.clear();

	for (TexturePage* aPage : mPages)
		DeletePage(aPage);
	mPages.clear();
	DeletePage(mWhiteTexture->mPage);
	delete mWhiteTexture;

	SDL_GL_DeleteContext(mContext);		// frees the other objects as well
	mContext = NULL;
	mWhiteTexture = NULL;
}

void GLInterface::UpdateLayout()
{
	int aWindowWidth, aWindowHeight;
	SDL_GetWindowSize(mWindow, &aWindowWidth, &aWindowHeight);
	int aWidth = aWindowWidth;
	int aHeight = aWindowWidth * mHeight / mWidth;
	if (aHeight > aWindowHeight)
	{
		aHeight = aWindowHeight;
		aWidth = aWindowHeight * mWidth / mHeight;
	}
	mPresentRect = Rect((aWindowWidth - aWidth) / 2, (aWindowHeight - aHeight) / 2, max(aWidth, 1), max(aHeight, 1));
}

void GLInterface::RemapMouse(int& theX, int& theY)
{
	UpdateLayout();
	theX = (int)floorf((theX - mPresentRect.mX) * (float)mWidth / mPresentRect.mWidth);
	theY = (int)floorf((theY - mPresentRect.mY) * (float)mHeight / mPresentRect.mHeight);
}

void GLInterface::BeginFrame()
{
	mFrameBegun = true;
	mCurFrameDrawCalls = 0;
	mCurFrameVertices = 0;

	int aDrawableWidth, aDrawableHeight;
	SDL_GL_GetDrawableSize(mWindow, &aDrawableWidth, &aDrawableHeight);
	mDirect = aDrawableWidth == mWidth && aDrawableHeight == mHeight;
	if (mDirect)
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	else
	{
		if (mScreenFramebuffer == 0)
		{
			TexturePage* aPage = CreatePage(mWidth, mHeight, NULL, false);
			mScreenTexture = aPage->mTexture;
			delete aPage;
			glGenFramebuffers(1, &mScreenFramebuffer);
			glBindFramebuffer(GL_FRAMEBUFFER, mScreenFramebuffer);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mScreenTexture, 0);
		}
		glBindFramebuffer(GL_FRAMEBUFFER, mScreenFramebuffer);
	}
	glViewport(0, 0, mWidth, mHeight);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	glUseProgram(mProgram);
}

void GLInterface::Flush()
{
	if (mDrawCalls.empty())
		return;

	glBufferData(GL_ARRAY_BUFFER, mVertices.size() * sizeof(GLVertex), mVertices.data(), GL_STREAM_DRAW);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, mIndices.size() * sizeof(uint16_t), mIndices.data(), GL_STREAM_DRAW);

	bool isBlending = true;
	TexturePage* aLastPage = NULL;
	for (const DrawCall& aCall : mDrawCalls)
	{
		const DrawState& aState = aCall.mState;
		TexturePage* aPage = aState.mPage;
		if (aPage != aLastPage)
			glBindTexture(GL_TEXTURE_2D, aPage->mTexture);
		aLastPage = aPage;
		if (aPage->mLinear != aState.mLinear)
		{
			aPage->mLinear = aState.mLinear;
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, aState.mLinear ? GL_LINEAR : GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, aState.mLinear ? GL_LINEAR : GL_NEAREST);
		}
		if (aPage->mWrap != aState.mWrap)
		{
			aPage->mWrap = aState.mWrap;
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, aState.mWrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, aState.mWrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
		}
		if (isBlending == aState.mOpaque)
		{
			isBlending = !aState.mOpaque;
			if (isBlending)
				glEnable(GL_BLEND);
			else
				glDisable(GL_BLEND);
		}
		glDrawElements(GL_TRIANGLES, aCall.mNumIndices, GL_UNSIGNED_SHORT, (void*)(aCall.mFirstIndex * sizeof(uint16_t)));
	}

	if (!isBlending)
		glEnable(GL_BLEND);

	mCurFrameDrawCalls += (int)mDrawCalls.size();
	mCurFrameVertices += (int)mVertices.size();
	mDrawCalls.clear();
	mVertices.clear();
	mIndices.clear();
	mBatchSerial++;
}

void GLInterface::Redraw()
{
	if (!mFrameBegun)
		return;

	Flush();

	if (!mDirect)
	{
		int aDrawableWidth, aDrawableHeight, aWindowWidth, aWindowHeight;
		SDL_GL_GetDrawableSize(mWindow, &aDrawableWidth, &aDrawableHeight);
		SDL_GetWindowSize(mWindow, &aWindowWidth, &aWindowHeight);
		UpdateLayout();

		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glViewport(0, 0, aDrawableWidth, aDrawableHeight);
		glClear(GL_COLOR_BUFFER_BIT);
		glDisable(GL_BLEND);
		glUseProgram(mPresentProgram);
		glUniform2f(mPresentScale, 2.0f / aWindowWidth, 2.0f / aWindowHeight);
		glBindTexture(GL_TEXTURE_2D, mScreenTexture);

		float x1 = mPresentRect.mX - 0.5f, x2 = x1 + mPresentRect.mWidth;
		float y1 = mPresentRect.mY - 0.5f, y2 = y1 + mPresentRect.mHeight;
		const GLVertex aVertices[4] = { { x1, y1, 0, 1, 0 }, { x1, y2, 0, 0, 0 }, { x2, y1, 1, 1, 0 }, { x2, y2, 1, 0, 0 } };
		glBufferData(GL_ARRAY_BUFFER, sizeof(aVertices), aVertices, GL_STREAM_DRAW);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	}

	SDL_GL_SwapWindow(mWindow);
	mFrameBegun = false;
	mNumDrawCalls = mCurFrameDrawCalls;
	mNumVertices = mCurFrameVertices;
}

void GLInterface::ReadScreen(ImageLib::Image* theImage)
{
	Flush();
	for (int y = 0; y < mHeight; y++)
		glReadPixels(0, mHeight - 1 - y, mWidth, 1, GL_RGBA, GL_UNSIGNED_BYTE, theImage->mBits + y * mWidth);

	for (int i = 0; i < mWidth * mHeight; i++)
	{
		uint32_t c = theImage->mBits[i];
		theImage->mBits[i] = 0xFF000000 | ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF);
	}
}

///////////////////////////////////////////////////////////////////////////////
// Textures

// Finds room for an image. Shared pages are only emptied as a whole
void GLInterface::PlaceTexture(TextureData* theData, int theWidth, int theHeight)
{
	theData->mWidth = theWidth;
	theData->mHeight = theHeight;
	theData->mPage = NULL;
	theData->mX = theData->mY = 0;
	bool isShared = max(theWidth, theHeight) <= MAX_SHARED_SIZE && theWidth * theHeight <= MAX_SHARED_AREA;
	if (isShared)
	{
		// With a border, because the filter also reads the pixels next to the image
		for (size_t i = 0; i < mPages.size() && theData->mPage == NULL; i++)
			if (FindPlace(mPages[i], theWidth + 2, theHeight + 2, theData->mX, theData->mY))
				theData->mPage = mPages[i];
		if (theData->mPage == NULL)
		{
			theData->mPage = CreatePage(SHARED_PAGE_SIZE, SHARED_PAGE_SIZE, NULL, true);
			mPages.push_back(theData->mPage);
			FindPlace(theData->mPage, theWidth + 2, theHeight + 2, theData->mX, theData->mY);
		}
		theData->mX++;
		theData->mY++;
		theData->mScaleX = theData->mScaleY = 1.0f / SHARED_PAGE_SIZE;
	}
	else
	{
		theData->mPage = CreatePage(theWidth, theHeight, NULL, false);
		theData->mScaleX = 1.0f / theWidth;
		theData->mScaleY = 1.0f / theHeight;
	}
	theData->mPage->mNumImages++;
}

void GLInterface::DeleteTexture(TextureData* theData)
{
	TexturePage* aPage = theData->mPage;
	if (--aPage->mNumImages == 0)
	{
		if (aPage->mBatchSerial == mBatchSerial)
			Flush();
		if (aPage->mShared)
			aPage->mSkyline.assign(1, Point(0, 0));
		else
			DeletePage(aPage);
	}
	delete theData;
}

bool GLInterface::CreateImageTexture(MemoryImage *theImage)
{
	TextureData* aData = (TextureData*)theImage->mD3DData;
	if (aData != NULL && aData->mBitsChangedCount == theImage->mBitsChangedCount)
		return true;

	const int aWidth = theImage->mWidth, aHeight = theImage->mHeight;
	if (aWidth <= 0 || aHeight <= 0)
		return false;

	uint32_t* aBits = theImage->GetBits();
	if (aData == NULL || aData->mWidth != aWidth || aData->mHeight != aHeight)
	{
		RemoveMemoryImage(theImage);
		aData = new TextureData();
		aData->mBatchSerial = -1;
		PlaceTexture(aData, aWidth, aHeight);
		theImage->mD3DData = aData;
		mImageSet.insert(theImage);
	}
	else if (aData->mBatchSerial == mBatchSerial)
		Flush();
	aData->mBitsChangedCount = theImage->mBitsChangedCount;
	FindParts(aData, aBits);

	const int aBorder = aData->mPage->mShared ? 1 : 0;
	const int aFullWidth = aWidth + 2 * aBorder, aFullHeight = aHeight + 2 * aBorder;
	static std::vector<uint32_t> aBuffer;
	aBuffer.resize(aFullWidth * aFullHeight);
	for (int y = 0; y < aFullHeight; y++)
	{
		const uint32_t* aSrc = aBits + max(0, min(y - aBorder, aHeight - 1)) * aWidth;
		uint32_t* aDest = &aBuffer[y * aFullWidth + aBorder];
		for (int x = 0; x < aWidth; x++)
			aDest[x] = Premultiply(aSrc[x]);
		if (aBorder)
		{
			aDest[-1] = aDest[0];
			aDest[aWidth] = aDest[aWidth - 1];
		}
	}
	glBindTexture(GL_TEXTURE_2D, aData->mPage->mTexture);
	glTexSubImage2D(GL_TEXTURE_2D, 0, aData->mX - aBorder, aData->mY - aBorder, aFullWidth, aFullHeight, GL_RGBA, GL_UNSIGNED_BYTE, aBuffer.data());
	if (aBuffer.capacity() > 1024 * 1024)
		std::vector<uint32_t>().swap(aBuffer);

	if (theImage->mPurgeBits)
		theImage->PurgeBits();
	return true;
}

TextureData* GLInterface::GetTexture(Image* theImage)
{
	MemoryImage* anImage = (MemoryImage*)theImage;
	return CreateImageTexture(anImage) ? (TextureData*)anImage->mD3DData : NULL;
}

bool GLInterface::RecoverBits(MemoryImage* theImage)
{
	TextureData* aData = (TextureData*)theImage->mD3DData;
	if (aData == NULL || aData->mBitsChangedCount != theImage->mBitsChangedCount || 
		aData->mWidth != theImage->mWidth || aData->mHeight != theImage->mHeight)
		return false;	// bits have changed since texture was created

	GLint anOldFramebuffer = 0;
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &anOldFramebuffer);
	GLuint aFramebuffer;
	glGenFramebuffers(1, &aFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, aFramebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, aData->mPage->mTexture, 0);
	bool success = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	if (success)
	{
		glReadPixels(aData->mX, aData->mY, aData->mWidth, aData->mHeight, GL_RGBA, GL_UNSIGNED_BYTE, theImage->mBits);
		for (int i = 0; i < aData->mWidth * aData->mHeight; i++)
		{
			uint32_t c = theImage->mBits[i], anAlpha = c >> 24;
			if (anAlpha != 0 && anAlpha != 255)
				theImage->mBits[i] = (anAlpha << 24) | (min(((c >> 16) & 0xFF) * 255 / anAlpha, 255u) << 16) |
					(min(((c >> 8) & 0xFF) * 255 / anAlpha, 255u) << 8) | min((c & 0xFF) * 255 / anAlpha, 255u);
		}
	}
	glBindFramebuffer(GL_FRAMEBUFFER, anOldFramebuffer);
	glDeleteFramebuffers(1, &aFramebuffer);
	return success;
}

void GLInterface::RemoveMemoryImage(MemoryImage *theImage)
{
	TextureData* aData = (TextureData*)theImage->mD3DData;
	if (aData != NULL)
	{
		if (aData->mBatchSerial == mBatchSerial)
			Flush();
		DeleteTexture(aData);
		theImage->mD3DData = NULL;
		mImageSet.erase(theImage);
	}
}

///////////////////////////////////////////////////////////////////////////////
// Collecting geometry

GLVertex* GLInterface::AddPrimitive(TextureData* theTexture, bool linearFilter, bool isOpaque, int theNumVertices, int theNumIndices, uint16_t*& theIndices, int& theFirstVertex)
{
	if (!mFrameBegun)
		BeginFrame();
	if (mVertices.size() + theNumVertices > (size_t)MAX_BATCH_VERTICES)
		Flush();

	if (theTexture == NULL)
		theTexture = mWhiteTexture;
	theTexture->mBatchSerial = theTexture->mPage->mBatchSerial = mBatchSerial;

	DrawState aState = { theTexture->mPage, linearFilter, mWrap, isOpaque };
	if (mDrawCalls.empty() || !(mDrawCalls.back().mState == aState))
		mDrawCalls.push_back(DrawCall{ aState, (int)mIndices.size(), 0 });
	mDrawCalls.back().mNumIndices += theNumIndices;

	theFirstVertex = (int)mVertices.size();
	mVertices.resize(mVertices.size() + theNumVertices);
	mIndices.resize(mIndices.size() + theNumIndices);
	theIndices = &mIndices[mIndices.size() - theNumIndices];
	return &mVertices[theFirstVertex];
}

void GLInterface::AddPolygon(TextureData* theTexture, bool linearFilter, const GLVertex* theVertices, int theNumVertices, bool isOpaque)
{
	uint16_t* anIndices;
	int aFirst;
	GLVertex* aDest = AddPrimitive(theTexture, linearFilter, isOpaque, theNumVertices, (theNumVertices - 2) * 3, anIndices, aFirst);
	memcpy(aDest, theVertices, theNumVertices * sizeof(GLVertex));
	for (int i = 2; i < theNumVertices; i++)
	{
		*anIndices++ = aFirst;
		*anIndices++ = aFirst + i - 1;
		*anIndices++ = aFirst + i;
	}
}

static GLVertex Interpolate(const GLVertex &v1, const GLVertex &v2, float t)
{
	GLVertex aVertex;
	aVertex.x = v1.x + t*(v2.x-v1.x);
	aVertex.y = v1.y + t*(v2.y-v1.y);
	aVertex.u = v1.u + t*(v2.u-v1.u);
	aVertex.v = v1.v + t*(v2.v-v1.v);
	aVertex.color = v1.color;
	if (v1.color != v2.color)
	{
		aVertex.color = 0;
		for (int aShift = 0; aShift < 32; aShift += 8)
		{
			int c1 = (v1.color >> aShift) & 0xFF;
			int c2 = (v2.color >> aShift) & 0xFF;
			aVertex.color |= (uint32_t)(int)(c1 + t*(c2 - c1)) << aShift;
		}
	}
	return aVertex;
}

// Keeps the part of the polygon where theSign * coordinate >= theSign * theLimit
template <float GLVertex::*COORD>
static void ClipEdge(std::vector<GLVertex>& theIn, std::vector<GLVertex>& theOut, float theSign, float theLimit)
{
	theOut.clear();
	for (size_t i = 0; i < theIn.size(); i++)
	{
		const GLVertex& v1 = theIn[i == 0 ? theIn.size() - 1 : i - 1];
		const GLVertex& v2 = theIn[i];
		bool in1 = (v1.*COORD - theLimit) * theSign >= 0;
		bool in2 = (v2.*COORD - theLimit) * theSign >= 0;
		if (in1 != in2)
			theOut.push_back(Interpolate(v1, v2, (theLimit - v1.*COORD) / (v2.*COORD - v1.*COORD)));
		if (in2)
			theOut.push_back(v2);
	}
	theIn.swap(theOut);
}

void GLInterface::AddPolygonClipped(TextureData* theTexture, bool linearFilter, const GLVertex* theVertices, int theNumVertices, const Rect* theClipRect, bool isOpaque)
{
	if (theClipRect != NULL)
	{
		// The edges of the pixels, not their centres
		float aLeft = theClipRect->mX - 0.5f;
		float aTop = theClipRect->mY - 0.5f;
		float aRight = aLeft + theClipRect->mWidth;
		float aBottom = aTop + theClipRect->mHeight;

		float aMinX = theVertices[0].x, aMaxX = aMinX;
		float aMinY = theVertices[0].y, aMaxY = aMinY;
		for (int i = 1; i < theNumVertices; i++)
		{
			aMinX = std::min(aMinX, theVertices[i].x);
			aMaxX = std::max(aMaxX, theVertices[i].x);
			aMinY = std::min(aMinY, theVertices[i].y);
			aMaxY = std::max(aMaxY, theVertices[i].y);
		}
		if (aMaxX <= aLeft || aMinX >= aRight || aMaxY <= aTop || aMinY >= aBottom)
			return;

		if (aMinX < aLeft || aMaxX > aRight || aMinY < aTop || aMaxY > aBottom)
		{
			static std::vector<GLVertex> aList, aTemp;
			aList.assign(theVertices, theVertices + theNumVertices);
			ClipEdge<&GLVertex::x>(aList, aTemp, 1, aLeft);
			ClipEdge<&GLVertex::y>(aList, aTemp, 1, aTop);
			ClipEdge<&GLVertex::x>(aList, aTemp, -1, aRight);
			ClipEdge<&GLVertex::y>(aList, aTemp, -1, aBottom);
			if (aList.size() >= 3)
				AddPolygon(theTexture, linearFilter, aList.data(), (int)aList.size(), isOpaque);
			return;
		}
	}
	AddPolygon(theTexture, linearFilter, theVertices, theNumVertices, isOpaque);
}

///////////////////////////////////////////////////////////////////////////////
// Drawing

void GLInterface::PushTransform(const SexyMatrix3 &theTransform, bool concatenate)
{
	if (mTransformStack.empty() || !concatenate)
		mTransformStack.push_back(theTransform);
	else
		mTransformStack.push_back(theTransform*mTransformStack.back());
}
	
void GLInterface::PopTransform()
{
	if (!mTransformStack.empty())
		mTransformStack.pop_back();
}

void GLInterface::Blt(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Color& theColor, int theDrawMode, bool linearFilter)
{
	if (!mTransformStack.empty())
	{
		BltClipF(theImage,theX,theY,theSrcRect,NULL,theColor,theDrawMode);
		return;
	}

	if (theSrcRect.mWidth <= 0 || theSrcRect.mHeight <= 0)
		return;

	TextureData* aTexture = GetTexture(theImage);
	if (aTexture == NULL)
		return;

	// Without a filter the pixels move to whole positions. This way it's the same with one, and that saves draw calls
	if (!linearFilter)
	{
		theX = ceilf(theX - 0.5f);
		theY = ceilf(theY - 0.5f);
	}

	SexyMatrix3 aMatrix;
	aMatrix.LoadIdentity();
	aMatrix.m02 = theX - 0.5f;
	aMatrix.m12 = theY - 0.5f;
	AddImage(aTexture, theSrcRect, aMatrix, theColor, theDrawMode, true, NULL);
}

// theMatrix goes from the pixels of theSrcRect to the screen
void GLInterface::AddImage(TextureData* theTexture, const Rect& theSrcRect, const SexyMatrix3& theMatrix, const Color& theColor, int theDrawMode, bool linearFilter, const Rect* theClipRect)
{
	const uint32_t aColor = PackColor(theColor, theDrawMode);
	auto addRect = [&](const Rect& theRect, bool isOpaque)
	{
		// Relative to theSrcRect
		float x1 = theRect.mX - theSrcRect.mX, x2 = x1 + theRect.mWidth;
		float y1 = theRect.mY - theSrcRect.mY, y2 = y1 + theRect.mHeight;
		float u1 = (theTexture->mX + theRect.mX) * theTexture->mScaleX, u2 = u1 + theRect.mWidth * theTexture->mScaleX;
		float v1 = (theTexture->mY + theRect.mY) * theTexture->mScaleY, v2 = v1 + theRect.mHeight * theTexture->mScaleY;
		const SexyMatrix3& m = theMatrix;
		const GLVertex aVertices[4] =
		{
			{ m.m00*x1 + m.m01*y1 + m.m02, m.m10*x1 + m.m11*y1 + m.m12, u1, v1, aColor },
			{ m.m00*x1 + m.m01*y2 + m.m02, m.m10*x1 + m.m11*y2 + m.m12, u1, v2, aColor },
			{ m.m00*x2 + m.m01*y2 + m.m02, m.m10*x2 + m.m11*y2 + m.m12, u2, v2, aColor },
			{ m.m00*x2 + m.m01*y1 + m.m02, m.m10*x2 + m.m11*y1 + m.m12, u2, v1, aColor }
		};
		AddPolygonClipped(theTexture, linearFilter, aVertices, 4, theClipRect, isOpaque);
	};

	// Turned parts could show gaps where they meet
	if (!theTexture->mParts.empty() && theMatrix.m01 == 0 && theMatrix.m10 == 0)
	{
		for (const TextureData::Part& aPart : theTexture->mParts)
		{
			Rect aRect = aPart.mRect.Intersection(theSrcRect);
			if (aRect.mWidth > 0 && aRect.mHeight > 0)
				addRect(aRect, aPart.mOpaque && (aColor >> 24) == 255);
		}
		return;
	}

	Rect aRect = theTexture->mBounds.Intersection(theSrcRect);
	if (aRect.mWidth > 0 && aRect.mHeight > 0)
		addRect(aRect, false);
}

void GLInterface::BltMirror(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Color& theColor, int theDrawMode, bool linearFilter)
{
	SexyTransform2D aTransform;		

	aTransform.Translate(-theSrcRect.mWidth,0);
	aTransform.Scale(-1, 1);
	aTransform.Translate(theX, theY);

	if (theX == floorf(theX) && theY == floorf(theY))
		linearFilter = true;
	BltTransformed(theImage,NULL,theColor,theDrawMode,theSrcRect,aTransform,linearFilter);
}

void GLInterface::BltClipF(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Rect *theClipRect, const Color& theColor, int theDrawMode)
{
	SexyTransform2D aTransform;
	aTransform.Translate(theX, theY);

	BltTransformed(theImage,theClipRect,theColor,theDrawMode,theSrcRect,aTransform,true);
}

void GLInterface::StretchBlt(Image* theImage,  const Rect& theDestRect, const Rect& theSrcRect, const Rect* theClipRect, const Color &theColor, int theDrawMode, bool fastStretch, bool mirror)
{
	float xScale = (float)theDestRect.mWidth / theSrcRect.mWidth;
	float yScale = (float)theDestRect.mHeight / theSrcRect.mHeight;

	SexyTransform2D aTransform;
	if (mirror)
	{
		aTransform.Translate(-theSrcRect.mWidth,0);
		aTransform.Scale(-xScale, yScale);
	}
	else
		aTransform.Scale(xScale, yScale);

	aTransform.Translate(theDestRect.mX, theDestRect.mY);
	BltTransformed(theImage,theClipRect,theColor,theDrawMode,theSrcRect,aTransform,!fastStretch);
}

void GLInterface::BltRotated(Image* theImage, float theX, float theY, const Rect* theClipRect, const Color& theColor, int theDrawMode, double theRot, float theRotCenterX, float theRotCenterY, const Rect &theSrcRect)
{
	SexyTransform2D aTransform;

	aTransform.Translate(-theRotCenterX, -theRotCenterY);
	aTransform.RotateRad(theRot);
	aTransform.Translate(theX+theRotCenterX,theY+theRotCenterY);

	BltTransformed(theImage,theClipRect,theColor,theDrawMode,theSrcRect,aTransform,true);
}

void GLInterface::BltTransformed(Image* theImage, const Rect* theClipRect, const Color& theColor, int theDrawMode, const Rect &theSrcRect, const SexyMatrix3 &theTransform, bool linearFilter, float theX, float theY, bool center)
{
	if (theSrcRect.mWidth <= 0 || theSrcRect.mHeight <= 0)
		return;

	TextureData* aTexture = GetTexture(theImage);
	if (aTexture == NULL)
		return;

	SexyMatrix3 aCombined;
	const SexyMatrix3* aTrans = &theTransform;
	if (!mTransformStack.empty())
	{
		linearFilter = true;	// force linear filtering in the case of a global transform
		if (theX!=0 || theY!=0)
		{
			SexyTransform2D aTransform;
			if (center)
				aTransform.Translate(-theSrcRect.mWidth/2.0f,-theSrcRect.mHeight/2.0f);

			aTransform = theTransform * aTransform;
			aTransform.Translate(theX,theY);
			aCombined = mTransformStack.back() * aTransform;
			theX = 0;
			theY = 0;
			center = false;
		}
		else
			aCombined = mTransformStack.back() * theTransform;
		aTrans = &aCombined;
	}

	SexyMatrix3 aMatrix = *aTrans;
	aMatrix.m02 += theX;
	aMatrix.m12 += theY;
	if (center)
	{
		float x = -theSrcRect.mWidth / 2.0f, y = -theSrcRect.mHeight / 2.0f;
		aMatrix.m02 += aTrans->m00*x + aTrans->m01*y;
		aMatrix.m12 += aTrans->m10*x + aTrans->m11*y;
	}
	else
	{
		aMatrix.m02 -= 0.5f;
		aMatrix.m12 -= 0.5f;
	}
	if (!linearFilter && fabsf(aMatrix.m00) == 1 && aMatrix.m11 == 1 && aMatrix.m01 == 0 && aMatrix.m10 == 0)
	{
		// As in Blt
		aMatrix.m02 = ceilf(aMatrix.m02) - 0.5f;
		aMatrix.m12 = ceilf(aMatrix.m12) - 0.5f;
		linearFilter = true;
	}
	AddImage(aTexture, theSrcRect, aMatrix, theColor, theDrawMode, linearFilter, theClipRect);
}

void GLInterface::DrawLine(double theStartX, double theStartY, double theEndX, double theEndY, const Color& theColor, int theDrawMode)
{
	SexyVector2 p1(theStartX,theStartY);
	SexyVector2 p2(theEndX,theEndY);
	if (!mTransformStack.empty())
	{
		p1 = mTransformStack.back()*p1;
		p2 = mTransformStack.back()*p2;
	}

	// A one pixel wide rectangle that includes both end points
	float dx = p2.x - p1.x, dy = p2.y - p1.y;
	float aLength = sqrtf(dx*dx + dy*dy);
	if (aLength > 0)
	{
		dx *= 0.5f / aLength;
		dy *= 0.5f / aLength;
	}
	else
		dx = 0.5f;

	uint32_t aColor = PackColor(theColor, theDrawMode);
	const GLVertex aVertices[4] =
	{
		{ p1.x - dx + dy, p1.y - dy - dx, 0, 0, aColor },
		{ p1.x - dx - dy, p1.y - dy + dx, 0, 0, aColor },
		{ p2.x + dx - dy, p2.y + dy + dx, 0, 0, aColor },
		{ p2.x + dx + dy, p2.y + dy - dx, 0, 0, aColor }
	};
	AddPolygon(NULL, true, aVertices, 4);
}

void GLInterface::FillRect(const Rect& theRect, const Color& theColor, int theDrawMode)
{
	float x1 = theRect.mX - 0.5f, x2 = x1 + theRect.mWidth;
	float y1 = theRect.mY - 0.5f, y2 = y1 + theRect.mHeight;
	uint32_t aColor = PackColor(theColor, theDrawMode);

	GLVertex aVertices[4] = { { x1, y1, 0, 0, aColor }, { x1, y2, 0, 0, aColor }, { x2, y2, 0, 0, aColor }, { x2, y1, 0, 0, aColor } };
	if (!mTransformStack.empty())
	{
		for (GLVertex& aVertex : aVertices)
		{
			SexyVector2 p = mTransformStack.back()*SexyVector2(aVertex.x, aVertex.y);
			aVertex.x = p.x - 0.5f;
			aVertex.y = p.y - 0.5f;
		}
	}
	AddPolygon(NULL, true, aVertices, 4);
}

void GLInterface::DrawTriangle(const TriVertex &p1, const TriVertex &p2, const TriVertex &p3, const Color &theColor, int theDrawMode)
{
	uint32_t aColor = PackColor(theColor, theDrawMode);
	const GLVertex aVertices[3] = 
	{
		{ p1.x, p1.y, 0, 0, p1.color ? PackColor(p1.color, theDrawMode) : aColor },
		{ p2.x, p2.y, 0, 0, p2.color ? PackColor(p2.color, theDrawMode) : aColor },
		{ p3.x, p3.y, 0, 0, p3.color ? PackColor(p3.color, theDrawMode) : aColor }
	};
	AddPolygon(NULL, true, aVertices, 3);
}

void GLInterface::FillPoly(const Point theVertices[], int theNumVertices, const Rect *theClipRect, const Color &theColor, int theDrawMode, int tx, int ty)
{
	if (theNumVertices<3)
		return;

	uint32_t aColor = PackColor(theColor, theDrawMode);
	std::vector<GLVertex> aList(theNumVertices);
	for (int i=0; i<theNumVertices; i++)
	{
		SexyVector2 v(theVertices[i].mX + tx, theVertices[i].mY + ty);
		if (!mTransformStack.empty())
			v = mTransformStack.back()*v;
		aList[i] = GLVertex{ v.x, v.y, 0, 0, aColor };
	}
	AddPolygonClipped(NULL, true, aList.data(), theNumVertices, theClipRect);
}

void GLInterface::DrawTrianglesTex(const TriVertex theVertices[][3], int theNumTriangles, const Color &theColor, int theDrawMode, Image *theTexture, float tx, float ty, bool blend)
{
	TextureData* aTexture = GetTexture(theTexture);
	if (aTexture == NULL)
		return;

	uint32_t aColor = PackColor(theColor, theDrawMode);
	const TriVertex* aSrc = theVertices[0];
	for (int aNumLeft = theNumTriangles * 3; aNumLeft > 0; )
	{
		int aCount = min(aNumLeft, MAX_BATCH_VERTICES / 3 * 3);
		uint16_t* anIndices;
		int aFirst;
		GLVertex* aDest = AddPrimitive(aTexture, blend, false, aCount, aCount, anIndices, aFirst);
		for (int i = 0; i < aCount; i++, aSrc++, aDest++)
		{
			aDest->x = aSrc->x + tx;
			aDest->y = aSrc->y + ty;
			aDest->u = (aTexture->mX + aSrc->u * aTexture->mWidth) * aTexture->mScaleX;
			aDest->v = (aTexture->mY + aSrc->v * aTexture->mHeight) * aTexture->mScaleY;
			aDest->color = aSrc->color ? PackColor(aSrc->color, theDrawMode) : aColor;
			anIndices[i] = aFirst + i;
		}
		aNumLeft -= aCount;
	}
}

void GLInterface::DrawTrianglesTexStrip(const TriVertex theVertices[], int theNumTriangles, const Color &theColor, int theDrawMode, Image *theTexture, float tx, float ty, bool blend)
{
	TriVertex aList[100][3];
	int aTriNum = 0;
	while (aTriNum < theNumTriangles)
	{
		int aMaxTriangles = min(100,theNumTriangles - aTriNum);
		for (int i=0; i<aMaxTriangles; i++)
		{
			aList[i][0] = theVertices[aTriNum];
			aList[i][1] = theVertices[aTriNum+1];
			aList[i][2] = theVertices[aTriNum+2];
			aTriNum++;
		}
		DrawTrianglesTex(aList,aMaxTriangles,theColor,theDrawMode,theTexture, tx, ty, blend);
	}
}

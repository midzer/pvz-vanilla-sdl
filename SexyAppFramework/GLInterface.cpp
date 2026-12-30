#include "GLInterface.h"
#include "Debug.h"
#include "GLImage.h"
#include "Graphics.h"
#include "SexyAppBase.h"
#include "../ImageLib/ImageLib.h"

#include <GLES2/gl2.h>

using namespace Sexy;

static const int MAX_BATCH_VERTICES = 65536;	// limit of the 16 bit indices

namespace Sexy
{
struct TextureData
{
	GLuint					mTexture;
	int						mWidth, mHeight;
	int						mBitsChangedCount;
	int						mBatchSerial;		// last batch that uses this texture
	bool					mLinear;
	bool					mWrap;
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

static TextureData* CreateTexture(int theWidth, int theHeight, const void* theBits)
{
	TextureData* aData = new TextureData();
	aData->mWidth = theWidth;
	aData->mHeight = theHeight;
	aData->mBitsChangedCount = 0;
	aData->mBatchSerial = -1;
	aData->mLinear = true;
	aData->mWrap = false;

	glGenTextures(1, &aData->mTexture);
	glBindTexture(GL_TEXTURE_2D, aData->mTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, theWidth, theHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, theBits);
	return aData;
}

static void DeleteTexture(TextureData* theData)
{
	glDeleteTextures(1, &theData->mTexture);
	delete theData;
}

static inline uint32_t PackColor(const Color& theColor)
{
	return ((uint32_t)(theColor.mAlpha & 0xFF) << 24) | ((theColor.mRed & 0xFF) << 16) | ((theColor.mGreen & 0xFF) << 8) | (theColor.mBlue & 0xFF);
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
	mWhiteTexture = CreateTexture(1, 1, &aWhite);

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

	SDL_GL_DeleteContext(mContext);		// frees the other objects as well
	mContext = NULL;
	delete mWhiteTexture;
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
			TextureData* aTexture = CreateTexture(mWidth, mHeight, NULL);
			mScreenTexture = aTexture->mTexture;
			delete aTexture;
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
	glUseProgram(mProgram);
}

void GLInterface::Flush()
{
	if (mDrawCalls.empty())
		return;

	glBufferData(GL_ARRAY_BUFFER, mVertices.size() * sizeof(GLVertex), mVertices.data(), GL_STREAM_DRAW);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, mIndices.size() * sizeof(uint16_t), mIndices.data(), GL_STREAM_DRAW);

	int aBlend = -1;
	for (const DrawCall& aCall : mDrawCalls)
	{
		const DrawState& aState = aCall.mState;
		TextureData* aTexture = aState.mTexture;
		glBindTexture(GL_TEXTURE_2D, aTexture->mTexture);
		if (aTexture->mLinear != aState.mLinear)
		{
			aTexture->mLinear = aState.mLinear;
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, aState.mLinear ? GL_LINEAR : GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, aState.mLinear ? GL_LINEAR : GL_NEAREST);
		}
		if (aTexture->mWrap != aState.mWrap)
		{
			aTexture->mWrap = aState.mWrap;
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, aState.mWrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, aState.mWrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
		}
		if (aBlend != (int)aState.mAdditive)
		{
			aBlend = aState.mAdditive;
			glBlendFunc(GL_SRC_ALPHA, aState.mAdditive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
		}
		glDrawElements(GL_TRIANGLES, aCall.mNumIndices, GL_UNSIGNED_SHORT, (void*)(aCall.mFirstIndex * sizeof(uint16_t)));
	}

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

bool GLInterface::CreateImageTexture(MemoryImage *theImage)
{
	TextureData* aData = (TextureData*)theImage->mD3DData;
	if (aData != NULL && aData->mBitsChangedCount == theImage->mBitsChangedCount)
		return true;

	if (theImage->mWidth <= 0 || theImage->mHeight <= 0)
		return false;

	uint32_t* aBits = theImage->GetBits();
	if (aData == NULL || aData->mWidth != theImage->mWidth || aData->mHeight != theImage->mHeight)
	{
		RemoveMemoryImage(theImage);
		aData = CreateTexture(theImage->mWidth, theImage->mHeight, aBits);
		theImage->mD3DData = aData;
		mImageSet.insert(theImage);
	}
	else
	{
		if (aData->mBatchSerial == mBatchSerial)
			Flush();
		glBindTexture(GL_TEXTURE_2D, aData->mTexture);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, aData->mWidth, aData->mHeight, GL_RGBA, GL_UNSIGNED_BYTE, aBits);
	}
	aData->mBitsChangedCount = theImage->mBitsChangedCount;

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
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, aData->mTexture, 0);
	bool success = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	if (success)
		glReadPixels(0, 0, aData->mWidth, aData->mHeight, GL_RGBA, GL_UNSIGNED_BYTE, theImage->mBits);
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

GLVertex* GLInterface::AddPrimitive(TextureData* theTexture, int theDrawMode, bool linearFilter, int theNumVertices, int theNumIndices, uint16_t*& theIndices, int& theFirstVertex)
{
	if (!mFrameBegun)
		BeginFrame();
	if (mVertices.size() + theNumVertices > (size_t)MAX_BATCH_VERTICES)
		Flush();

	if (theTexture == NULL)
		theTexture = mWhiteTexture;
	theTexture->mBatchSerial = mBatchSerial;

	DrawState aState = { theTexture, theDrawMode != Graphics::DRAWMODE_NORMAL, linearFilter, mWrap };
	if (mDrawCalls.empty() || !(mDrawCalls.back().mState == aState))
		mDrawCalls.push_back(DrawCall{ aState, (int)mIndices.size(), 0 });
	mDrawCalls.back().mNumIndices += theNumIndices;

	theFirstVertex = (int)mVertices.size();
	mVertices.resize(mVertices.size() + theNumVertices);
	mIndices.resize(mIndices.size() + theNumIndices);
	theIndices = &mIndices[mIndices.size() - theNumIndices];
	return &mVertices[theFirstVertex];
}

void GLInterface::AddPolygon(TextureData* theTexture, int theDrawMode, bool linearFilter, const GLVertex* theVertices, int theNumVertices)
{
	uint16_t* anIndices;
	int aFirst;
	GLVertex* aDest = AddPrimitive(theTexture, theDrawMode, linearFilter, theNumVertices, (theNumVertices - 2) * 3, anIndices, aFirst);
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

void GLInterface::AddPolygonClipped(TextureData* theTexture, int theDrawMode, bool linearFilter, const GLVertex* theVertices, int theNumVertices, const Rect* theClipRect)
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
				AddPolygon(theTexture, theDrawMode, linearFilter, aList.data(), (int)aList.size());
			return;
		}
	}
	AddPolygon(theTexture, theDrawMode, linearFilter, theVertices, theNumVertices);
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

	// At whole pixel positions both filters give the same result, and a uniform filter saves draw calls
	if (theX == floorf(theX) && theY == floorf(theY))
		linearFilter = true;

	float x1 = theX - 0.5f, x2 = x1 + theSrcRect.mWidth;
	float y1 = theY - 0.5f, y2 = y1 + theSrcRect.mHeight;
	float u1 = (float)theSrcRect.mX / aTexture->mWidth, u2 = (float)(theSrcRect.mX + theSrcRect.mWidth) / aTexture->mWidth;
	float v1 = (float)theSrcRect.mY / aTexture->mHeight, v2 = (float)(theSrcRect.mY + theSrcRect.mHeight) / aTexture->mHeight;
	uint32_t aColor = PackColor(theColor);

	const GLVertex aVertices[4] = { { x1, y1, u1, v1, aColor }, { x1, y2, u1, v2, aColor }, { x2, y2, u2, v2, aColor }, { x2, y1, u2, v1, aColor } };
	AddPolygon(aTexture, theDrawMode, linearFilter, aVertices, 4);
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

	float x1 = 0, y1 = 0;
	float aPixelCorrect = 0.5f;
	if (center)
	{
		x1 = -theSrcRect.mWidth/2.0f;
		y1 = -theSrcRect.mHeight/2.0f;
		aPixelCorrect = 0.0f;
	}
	float x2 = x1 + theSrcRect.mWidth;
	float y2 = y1 + theSrcRect.mHeight;
	float u1 = (float)theSrcRect.mX / aTexture->mWidth, u2 = (float)(theSrcRect.mX + theSrcRect.mWidth) / aTexture->mWidth;
	float v1 = (float)theSrcRect.mY / aTexture->mHeight, v2 = (float)(theSrcRect.mY + theSrcRect.mHeight) / aTexture->mHeight;
	uint32_t aColor = PackColor(theColor);

	GLVertex aVertices[4] = { { x1, y1, u1, v1, aColor }, { x1, y2, u1, v2, aColor }, { x2, y2, u2, v2, aColor }, { x2, y1, u2, v1, aColor } };
	for (GLVertex& aVertex : aVertices)
	{
		float x = aVertex.x, y = aVertex.y;
		aVertex.x = aTrans->m00*x + aTrans->m01*y + aTrans->m02 + theX - aPixelCorrect;
		aVertex.y = aTrans->m10*x + aTrans->m11*y + aTrans->m12 + theY - aPixelCorrect;
	}
	AddPolygonClipped(aTexture, theDrawMode, linearFilter, aVertices, 4, theClipRect);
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

	uint32_t aColor = PackColor(theColor);
	const GLVertex aVertices[4] =
	{
		{ p1.x - dx + dy, p1.y - dy - dx, 0, 0, aColor },
		{ p1.x - dx - dy, p1.y - dy + dx, 0, 0, aColor },
		{ p2.x + dx - dy, p2.y + dy + dx, 0, 0, aColor },
		{ p2.x + dx + dy, p2.y + dy - dx, 0, 0, aColor }
	};
	AddPolygon(NULL, theDrawMode, true, aVertices, 4);
}

void GLInterface::FillRect(const Rect& theRect, const Color& theColor, int theDrawMode)
{
	float x1 = theRect.mX - 0.5f, x2 = x1 + theRect.mWidth;
	float y1 = theRect.mY - 0.5f, y2 = y1 + theRect.mHeight;
	uint32_t aColor = PackColor(theColor);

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
	AddPolygon(NULL, theDrawMode, true, aVertices, 4);
}

void GLInterface::DrawTriangle(const TriVertex &p1, const TriVertex &p2, const TriVertex &p3, const Color &theColor, int theDrawMode)
{
	uint32_t aColor = PackColor(theColor);
	const GLVertex aVertices[3] = 
	{
		{ p1.x, p1.y, 0, 0, p1.color ? p1.color : aColor },
		{ p2.x, p2.y, 0, 0, p2.color ? p2.color : aColor },
		{ p3.x, p3.y, 0, 0, p3.color ? p3.color : aColor }
	};
	AddPolygon(NULL, theDrawMode, true, aVertices, 3);
}

void GLInterface::FillPoly(const Point theVertices[], int theNumVertices, const Rect *theClipRect, const Color &theColor, int theDrawMode, int tx, int ty)
{
	if (theNumVertices<3)
		return;

	uint32_t aColor = PackColor(theColor);
	std::vector<GLVertex> aList(theNumVertices);
	for (int i=0; i<theNumVertices; i++)
	{
		SexyVector2 v(theVertices[i].mX + tx, theVertices[i].mY + ty);
		if (!mTransformStack.empty())
			v = mTransformStack.back()*v;
		aList[i] = GLVertex{ v.x, v.y, 0, 0, aColor };
	}
	AddPolygonClipped(NULL, theDrawMode, true, aList.data(), theNumVertices, theClipRect);
}

void GLInterface::DrawTrianglesTex(const TriVertex theVertices[][3], int theNumTriangles, const Color &theColor, int theDrawMode, Image *theTexture, float tx, float ty, bool blend)
{
	TextureData* aTexture = GetTexture(theTexture);
	if (aTexture == NULL)
		return;

	uint32_t aColor = PackColor(theColor);
	const TriVertex* aSrc = theVertices[0];
	for (int aNumLeft = theNumTriangles * 3; aNumLeft > 0; )
	{
		int aCount = min(aNumLeft, MAX_BATCH_VERTICES / 3 * 3);
		uint16_t* anIndices;
		int aFirst;
		GLVertex* aDest = AddPrimitive(aTexture, theDrawMode, blend, aCount, aCount, anIndices, aFirst);
		for (int i = 0; i < aCount; i++, aSrc++, aDest++)
		{
			aDest->x = aSrc->x + tx;
			aDest->y = aSrc->y + ty;
			aDest->u = aSrc->u;
			aDest->v = aSrc->v;
			aDest->color = aSrc->color ? aSrc->color : aColor;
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

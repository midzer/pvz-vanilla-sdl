#ifndef __GLINTERFACE_H__
#define __GLINTERFACE_H__

#include "Common.h"
#include "MemoryImage.h"
#include "SexyMatrix.h"
#include "TriVertex.h"

namespace ImageLib { class Image; }

namespace Sexy
{

class GLImage;
class SexyAppBase;
struct TextureData;
struct TexturePage;

struct GLVertex
{
	float					x, y;		// a pixel's centre has integer coordinates, as in Direct3D 7
	float					u, v;
	uint32_t					color;		// 0xAARRGGBB
};

// Draws with OpenGL ES 2. Everything is collected in one vertex buffer per frame and only
// split into several draw calls where the texture or the blending changes.
class GLInterface
{
public:
	SexyAppBase*			mApp;
	SDL_Window*				mWindow;
	SDL_GLContext			mContext;
	int						mWidth;			// size of the game screen, independent of the window size
	int						mHeight;
	GLImage*				mScreenImage;

	std::vector<SexyMatrix3> mTransformStack;

	// Statistics of the last frame
	int						mNumDrawCalls;
	int						mNumVertices;

protected:
	struct DrawState
	{
		TexturePage*			mPage;
		bool					mLinear;
		bool					mWrap;
		bool					mOpaque;

		bool operator==(const DrawState& s) const { return mPage == s.mPage && mLinear == s.mLinear && mWrap == s.mWrap && mOpaque == s.mOpaque; }
	};

	struct DrawCall
	{
		DrawState				mState;
		int						mFirstIndex;
		int						mNumIndices;
	};

	std::set<MemoryImage*>	mImageSet;
	std::vector<GLVertex>	mVertices;
	std::vector<uint16_t>	mIndices;
	std::vector<DrawCall>	mDrawCalls;
	std::vector<TexturePage*> mPages;		// shared by the small images
	int						mBatchSerial;	// number of the batch being collected
	bool					mWrap;
	TextureData*			mWhiteTexture;

	unsigned int			mProgram;
	unsigned int			mPresentProgram;
	int						mPresentScale;
	unsigned int			mVertexBuffer;
	unsigned int			mIndexBuffer;
	unsigned int			mScreenFramebuffer;	// only used if the window size differs from the game screen
	unsigned int			mScreenTexture;
	bool					mFrameBegun;
	bool					mDirect;
	Rect					mPresentRect;	// where the game screen is in the window, in window coordinates

	int						mCurFrameDrawCalls;
	int						mCurFrameVertices;

protected:
	void					BeginFrame();
	void					UpdateLayout();
	GLVertex*				AddPrimitive(TextureData* theTexture, bool linearFilter, bool isOpaque, int theNumVertices, int theNumIndices, uint16_t*& theIndices, int& theFirstVertex);
	void					AddPolygon(TextureData* theTexture, bool linearFilter, const GLVertex* theVertices, int theNumVertices, bool isOpaque = false);
	void					AddPolygonClipped(TextureData* theTexture, bool linearFilter, const GLVertex* theVertices, int theNumVertices, const Rect* theClipRect, bool isOpaque = false);
	void					AddImage(TextureData* theTexture, const Rect& theSrcRect, const SexyMatrix3& theMatrix, const Color& theColor, int theDrawMode, bool linearFilter, const Rect* theClipRect);
	TextureData*			GetTexture(Image* theImage);
	void					PlaceTexture(TextureData* theData, int theWidth, int theHeight);
	void					DeleteTexture(TextureData* theData);

public:
	GLInterface(SexyAppBase* theApp);
	~GLInterface();

	bool					Init(SDL_Window* theWindow);	// shows an error message if it fails
	void					Cleanup();
	void					Redraw();						// brings the finished frame to the window
	void					RemapMouse(int& theX, int& theY);
	void					ReadScreen(ImageLib::Image* theImage);

	void					PushTransform(const SexyMatrix3 &theTransform, bool concatenate = true);
	void					PopTransform();
	
	void					Flush();
	void					RemoveMemoryImage(MemoryImage *theImage);

	void					SetTextureWrap(bool wrap) { mWrap = wrap; }	// repeating needs a texture size that is a power of two
	bool					CreateImageTexture(MemoryImage *theImage);
	bool					RecoverBits(MemoryImage* theImage);
	void					Blt(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Color& theColor, int theDrawMode, bool linearFilter = false);
	void					BltClipF(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Rect *theClipRect, const Color& theColor, int theDrawMode);
	void					BltMirror(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Color& theColor, int theDrawMode, bool linearFilter = false);
	void					StretchBlt(Image* theImage,  const Rect& theDestRect, const Rect& theSrcRect, const Rect* theClipRect, const Color &theColor, int theDrawMode, bool fastStretch, bool mirror = false);
	void					BltRotated(Image* theImage, float theX, float theY, const Rect* theClipRect, const Color& theColor, int theDrawMode, double theRot, float theRotCenterX, float theRotCenterY, const Rect& theSrcRect);
	void					BltTransformed(Image* theImage, const Rect* theClipRect, const Color& theColor, int theDrawMode, const Rect &theSrcRect, const SexyMatrix3 &theTransform, bool linearFilter, float theX = 0, float theY = 0, bool center = false);
	void					DrawLine(double theStartX, double theStartY, double theEndX, double theEndY, const Color& theColor, int theDrawMode);
	void					FillRect(const Rect& theRect, const Color& theColor, int theDrawMode);
	void					DrawTriangle(const TriVertex &p1, const TriVertex &p2, const TriVertex &p3, const Color &theColor, int theDrawMode);
	void					DrawTrianglesTex(const TriVertex theVertices[][3], int theNumTriangles, const Color &theColor, int theDrawMode, Image *theTexture, float tx = 0, float ty = 0, bool blend = true);
	void					DrawTrianglesTexStrip(const TriVertex theVertices[], int theNumTriangles, const Color &theColor, int theDrawMode, Image *theTexture, float tx = 0, float ty = 0, bool blend = true);
	void					FillPoly(const Point theVertices[], int theNumVertices, const Rect *theClipRect, const Color &theColor, int theDrawMode, int tx, int ty);
};

}

#endif //__GLINTERFACE_H__

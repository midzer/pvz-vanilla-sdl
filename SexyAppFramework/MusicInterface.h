#ifndef __MUSICINTERFACE_H__
#define __MUSICINTERFACE_H__

#include "Common.h"

struct openmpt_module_ext;
struct openmpt_module;
struct OggVorbis_File;

namespace Sexy
{

// One loaded piece of music, which is either a module (MO3) or an Ogg Vorbis file
class MusicInfo
{
	friend class MusicInterface;

protected:
	std::vector<uchar>		mFileData;
	openmpt_module_ext*		mModuleExt;
	openmpt_module*			mModule;
	OggVorbis_File*			mVorbisFile;
	size_t					mFilePosition;		// where the Ogg decoder is in mFileData
	bool					mPlaying;
	bool					mPaused;
	bool					mNoLoop;
	int						mLastOrder;
	int						mFramesInOrder;		// how long the current order has been playing

	int						Decode(float* theBuffer, int theNumFrames);

public:
	double					mVolume;
	double					mVolumeAdd;
	double					mVolumeCap;
	bool					mStopOnFade;

	MusicInfo();
	~MusicInfo();
	MusicInfo(const MusicInfo&) = delete;
	MusicInfo& operator=(const MusicInfo&) = delete;

	bool					Load(const std::string& theFileName);
	bool					IsModule() { return mModule != NULL; }
};

typedef std::map<int, MusicInfo> MusicMap;

// Offsets of a module are a packed order (low word) and row (high word), those of an Ogg file
// are a number of frames. -1 means to go on from the current position.
class MusicInterface
{
protected:
	MusicMap				mMusicMap;
	double					mGlobalVolume;

	MusicInfo*				Find(int theSongId);
	void					SetPosition(MusicInfo* theInfo, int theOffset);

public:
	MusicInterface();

	bool					LoadMusic(int theSongId, const std::string& theFileName);
	bool					IsLoaded(int theSongId) { return Find(theSongId) != NULL; }
	bool					IsModule(int theSongId);
	void					PlayMusic(int theSongId, int theOffset = 0, bool noLoop = false);
	void					StopMusic(int theSongId);
	void					PauseMusic(int theSongId);
	void					ResumeMusic(int theSongId);
	void					StopAllMusic();

	void					UnloadMusic(int theSongId);
	void					UnloadAllMusic();
	void					PauseAllMusic();
	void					ResumeAllMusic();

	void					FadeIn(int theSongId, int theOffset = -1, double theSpeed = 0.002, bool noLoop = false);
	void					FadeOut(int theSongId, bool stopSong = true, double theSpeed = 0.004);
	void					FadeOutAll(bool stopSong = true, double theSpeed = 0.004);
	void					SetSongVolume(int theSongId, double theVolume);
	void					SetSongMaxVolume(int theSongId, double theMaxVolume);
	bool					IsPlaying(int theSongId);

	void					SetVolume(double theVolume);
	void					Update();
	void					Render(float* theOutput, int theNumFrames);		// adds to theOutput, interleaved stereo

	// The rest is for modules only, except GetMusicPosition
	int						GetMusicPosition(int theSongId);		// an offset that can be given to PlayMusic
	uint32_t					GetMusicOrder(int theSongId);			// low word: order, high word: row * 4
	void					SetTrackMuted(int theSongId, int theTrack, bool isMuted);
	int						GetNumTracks(int theSongId);
	int						GetBPM(int theSongId);
	void					SetBPM(int theSongId, int theBPM);
	int						GetModSpeed(int theSongId);
	void					SetModSpeed(int theSongId, int theSpeed);

	// Goes to the start of an order and catches up with a song that has just started an order itself
	void					JumpToOrder(int theSongId, int theOrder, int theSongToFollow);
};

}

#endif //__MUSICINTERFACE_H__

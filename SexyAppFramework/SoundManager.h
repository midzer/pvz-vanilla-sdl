#ifndef __SOUNDMANAGER_H__
#define __SOUNDMANAGER_H__

#include "Common.h"

namespace Sexy
{

class SoundInstance;

#define MAX_SOURCE_SOUNDS	256
#define MAX_CHANNELS		32

struct SourceSound
{
	std::string				mFileName;
	std::vector<int16_t>	mSamples;		// interleaved
	int						mNumFrames = 0;	// 0 if this slot is free
	int						mChannels = 1;
	int						mSampleRate = 44100;
	double					mBaseVolume = 1.0;
	int						mBasePan = 0;
};

class SoundManager
{
	friend class SoundInstance;

protected:
	SourceSound				mSourceSounds[MAX_SOURCE_SOUNDS];
	SoundInstance*			mPlayingSounds[MAX_CHANNELS];
	double					mMasterVolume;

	int						FindFreeChannel();
	static bool				LoadOGGSound(SourceSound& theSound, const std::string& theFileName);
	static double			VolumeToGain(double theVolume);

public:
	SoundManager();
	~SoundManager();

	bool					LoadSound(unsigned int theSfxID, const std::string& theFilename);
	int						LoadSound(const std::string& theFilename);
	void					ReleaseSound(unsigned int theSfxID);

	void					SetVolume(double theVolume);
	bool					SetBaseVolume(unsigned int theSfxID, double theBaseVolume);
	bool					SetBasePan(unsigned int theSfxID, int theBasePan);

	SoundInstance*			GetSoundInstance(unsigned int theSfxID);

	void					ReleaseSounds();
	void					ReleaseChannels();
	void					StopAllSounds();
	int						GetFreeSoundId();
	int						GetNumSounds();

	void					Render(float* theOutput, int theNumFrames);		// adds to theOutput, interleaved stereo
};

}

#endif //__SOUNDMANAGER_H__

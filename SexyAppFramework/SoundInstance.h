#ifndef __SOUNDINSTANCE_H__
#define __SOUNDINSTANCE_H__

#include "Common.h"

namespace Sexy
{

class SoundManager;
struct SourceSound;

class SoundInstance
{
	friend class SoundManager;

protected:
	SoundManager*			mSoundManager;
	const SourceSound*		mSourceSound;
	bool					mAutoRelease;
	bool					mHasPlayed;
	bool					mReleased;
	bool					mPlaying;
	bool					mLooping;

	double					mBaseVolume;
	double					mVolume;
	int						mBasePan;
	int						mPan;
	double					mPitch;			// playback speed
	double					mPosition;		// in frames of the source sound
	float					mLeftGain;
	float					mRightGain;

	void					RehupVolume();
	void					Render(float* theOutput, int theNumFrames);

public:
	SoundInstance(SoundManager* theSoundManager, const SourceSound* theSourceSound);

	void					Release();
	void					SetBaseVolume(double theBaseVolume);
	void					SetBasePan(int theBasePan);
	void					AdjustPitch(double theNumSteps);
	void					SetVolume(double theVolume);
	void					SetPan(int thePosition); //-hundredth db to +hundredth db = left to right
	bool					Play(bool looping, bool autoRelease);
	void					Stop();
	bool					IsPlaying();
	bool					IsReleased();
	double					GetVolume();
	int						GetSoundPosition();
	void					SetSoundPosition(int thePosition);
};

}

#endif //__SOUNDINSTANCE_H__

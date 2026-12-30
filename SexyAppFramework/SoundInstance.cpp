#include "SoundInstance.h"
#include "SoundManager.h"
#include "AudioDevice.h"

using namespace Sexy;

SoundInstance::SoundInstance(SoundManager* theSoundManager, const SourceSound* theSourceSound)
{
	mSoundManager = theSoundManager;
	mSourceSound = theSourceSound;
	mAutoRelease = false;
	mHasPlayed = false;
	mReleased = false;
	mPlaying = false;
	mLooping = false;
	mBaseVolume = 1.0;
	mVolume = 1.0;
	mBasePan = 0;
	mPan = 0;
	mPitch = 1.0;
	mPosition = 0;
	RehupVolume();
}

void SoundInstance::RehupVolume()
{
	double aGain = SoundManager::VolumeToGain(mBaseVolume * mVolume * mSoundManager->mMasterVolume);

	// Panning only makes the other side quieter, in hundredths of a decibel
	int aPan = mBasePan + mPan;
	double anOtherGain = (abs(aPan) >= 10000) ? 0.0 : pow(10.0, -abs(aPan) / 2000.0);
	mLeftGain = (float) (aPan > 0 ? aGain * anOtherGain : aGain) / 32768.0f;
	mRightGain = (float) (aPan < 0 ? aGain * anOtherGain : aGain) / 32768.0f;
}

void SoundInstance::Release()
{
	Stop();
	mReleased = true;
}

void SoundInstance::SetVolume(double theVolume)
{
	mVolume = theVolume;
	RehupVolume();
}

void SoundInstance::SetPan(int thePosition)
{
	mPan = thePosition;
	RehupVolume();
}

void SoundInstance::SetBaseVolume(double theBaseVolume)
{
	mBaseVolume = theBaseVolume;
	RehupVolume();
}

void SoundInstance::SetBasePan(int theBasePan)
{
	mBasePan = theBasePan;
	RehupVolume();
}

bool SoundInstance::Play(bool looping, bool autoRelease)
{
	Stop();

	mHasPlayed = true;
	mAutoRelease = autoRelease;
	mLooping = looping;
	mPlaying = true;
	return true;
}

void SoundInstance::Stop()
{
	mPlaying = false;
	mPosition = 0;
	mAutoRelease = false;
}

void SoundInstance::AdjustPitch(double theNumSteps)
{
	mPitch = pow(1.0594630943592952645618252949463, theNumSteps);
}

bool SoundInstance::IsPlaying()
{
	return mPlaying;
}

bool SoundInstance::IsReleased()
{
	if ((!mReleased) && (mAutoRelease) && (mHasPlayed) && (!IsPlaying()))
		Release();

	return mReleased;
}

double SoundInstance::GetVolume()
{
	return mVolume;
}

int SoundInstance::GetSoundPosition()
{
	return (int) mPosition;
}

void SoundInstance::SetSoundPosition(int thePosition)
{
	mPosition = thePosition;
}

void SoundInstance::Render(float* theOutput, int theNumFrames)
{
	const int16_t* aSamples = mSourceSound->mSamples.data();
	const int aNumFrames = mSourceSound->mNumFrames;
	const int aChannels = mSourceSound->mChannels;
	const int aRightOffset = aChannels - 1;
	const double aStep = mPitch * mSourceSound->mSampleRate / AudioDevice::SAMPLE_RATE;

	while (theNumFrames > 0 && mPlaying)
	{
		if (mPosition >= aNumFrames)
		{
			if (!mLooping)
			{
				mPlaying = false;
				break;
			}
			mPosition = fmod(mPosition, aNumFrames);
		}

		int aCount = (int) min((double) theNumFrames, ceil((aNumFrames - mPosition) / aStep));

		if (mLeftGain == 0.0f && mRightGain == 0.0f)
			mPosition += aStep * aCount;
		else if (aStep == 1.0)
		{
			const int16_t* aSrc = aSamples + (int) mPosition * aChannels;
			for (int i = 0; i < aCount; i++, aSrc += aChannels)
			{
				theOutput[i * 2] += aSrc[0] * mLeftGain;
				theOutput[i * 2 + 1] += aSrc[aRightOffset] * mRightGain;
			}
			mPosition += aCount;
		}
		else
		{
			for (int i = 0; i < aCount; i++)
			{
				int anIndex = (int) mPosition;
				float aFrac = (float) (mPosition - anIndex);
				int aNext = anIndex + 1;
				if (aNext >= aNumFrames)
					aNext = mLooping ? 0 : anIndex;

				const int16_t* s1 = aSamples + anIndex * aChannels;
				const int16_t* s2 = aSamples + aNext * aChannels;
				theOutput[i * 2] += (s1[0] + (s2[0] - s1[0]) * aFrac) * mLeftGain;
				theOutput[i * 2 + 1] += (s1[aRightOffset] + (s2[aRightOffset] - s1[aRightOffset]) * aFrac) * mRightGain;
				mPosition += aStep;
			}
		}

		theOutput += aCount * 2;
		theNumFrames -= aCount;
	}

	if (!mLooping && mPosition >= aNumFrames)
		mPlaying = false;
}

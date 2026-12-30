#include "SoundManager.h"
#include "SoundInstance.h"
#include "../PakLib/PakInterface.h"
#include <vorbis/vorbisfile.h>

using namespace Sexy;

SoundManager::SoundManager()
{
	for (int i = 0; i < MAX_CHANNELS; i++)
		mPlayingSounds[i] = NULL;
	mMasterVolume = 1.0;
}

SoundManager::~SoundManager()
{
	ReleaseChannels();
}

int SoundManager::FindFreeChannel()
{
	for (int i = 0; i < MAX_CHANNELS; i++)
	{
		if (mPlayingSounds[i] != NULL && mPlayingSounds[i]->IsReleased())
		{
			delete mPlayingSounds[i];
			mPlayingSounds[i] = NULL;
		}
		if (mPlayingSounds[i] == NULL)
			return i;
	}

	return -1;
}

// The volume curve of the original, which gave DirectSound hundredths of a decibel
double SoundManager::VolumeToGain(double theVolume)
{
	int aVol = (int) ((log10(1 + theVolume * 9) - 1.0) * 2333);
	if (aVol < -2000)
		return 0.0;
	return pow(10.0, min(aVol, 0) / 2000.0);
}

void SoundManager::SetVolume(double theVolume)
{
	mMasterVolume = theVolume;

	for (int i = 0; i < MAX_CHANNELS; i++)
		if (mPlayingSounds[i] != NULL)
			mPlayingSounds[i]->RehupVolume();
}

bool SoundManager::LoadOGGSound(SourceSound& theSound, const std::string& theFileName)
{
	PFILE* aFile = p_fopen(theFileName.c_str(), "rb");
	if (aFile == NULL)
		return false;

	OggVorbis_File aVorbisFile;
	if (ov_open_callbacks(aFile, &aVorbisFile, NULL, 0, OV_CALLBACKS_DEFAULT) < 0)
	{
		p_fclose(aFile);
		return false;
	}

	vorbis_info* anInfo = ov_info(&aVorbisFile, -1);
	int64 aNumFrames = ov_pcm_total(&aVorbisFile, -1);
	bool success = anInfo->channels >= 1 && anInfo->channels <= 2 && aNumFrames > 0;
	if (success)
	{
		theSound.mChannels = anInfo->channels;
		theSound.mSampleRate = anInfo->rate;
		theSound.mSamples.resize(aNumFrames * theSound.mChannels);

		char* aBuffer = (char*) theSound.mSamples.data();
		int aNumBytes = theSound.mSamples.size() * sizeof(int16_t);
		int aPosition = 0;
		while (aPosition < aNumBytes)
		{
			int aStream;
			int aNumRead = ov_read(&aVorbisFile, aBuffer + aPosition, aNumBytes - aPosition, 0, 2, 1, &aStream);
			if (aNumRead <= 0)
				break;
			aPosition += aNumRead;
		}

		theSound.mNumFrames = aPosition / (sizeof(int16_t) * theSound.mChannels);
		success = theSound.mNumFrames > 0;
	}

	ov_clear(&aVorbisFile);		// closes the file
	return success;
}

bool SoundManager::LoadSound(unsigned int theSfxID, const std::string& theFilename)
{
	if (theSfxID >= MAX_SOURCE_SOUNDS)
		return false;

	ReleaseSound(theSfxID);

	if (!LoadOGGSound(mSourceSounds[theSfxID], theFilename + ".ogg"))
	{
		ReleaseSound(theSfxID);
		return false;
	}

	mSourceSounds[theSfxID].mFileName = theFilename;
	return true;
}

int SoundManager::LoadSound(const std::string& theFilename)
{
	for (int i = 0; i < MAX_SOURCE_SOUNDS; i++)
		if (mSourceSounds[i].mNumFrames > 0 && mSourceSounds[i].mFileName == theFilename)
			return i;

	for (int i = MAX_SOURCE_SOUNDS - 1; i >= 0; i--)
		if (mSourceSounds[i].mNumFrames == 0)
			return LoadSound(i, theFilename) ? i : -1;

	return -1;
}

void SoundManager::ReleaseSound(unsigned int theSfxID)
{
	if (theSfxID >= MAX_SOURCE_SOUNDS)
		return;

	// Nothing may keep playing it
	for (int i = 0; i < MAX_CHANNELS; i++)
		if (mPlayingSounds[i] != NULL && mPlayingSounds[i]->mSourceSound == &mSourceSounds[theSfxID])
			mPlayingSounds[i]->mPlaying = false;

	SourceSound& aSound = mSourceSounds[theSfxID];
	aSound.mFileName.clear();
	aSound.mSamples = std::vector<int16_t>();
	aSound.mNumFrames = 0;
}

int SoundManager::GetFreeSoundId()
{
	for (int i = 0; i < MAX_SOURCE_SOUNDS; i++)
		if (mSourceSounds[i].mNumFrames == 0)
			return i;

	return -1;
}

int SoundManager::GetNumSounds()
{
	int aCount = 0;
	for (int i = 0; i < MAX_SOURCE_SOUNDS; i++)
		if (mSourceSounds[i].mNumFrames > 0)
			aCount++;

	return aCount;
}

bool SoundManager::SetBaseVolume(unsigned int theSfxID, double theBaseVolume)
{
	if (theSfxID >= MAX_SOURCE_SOUNDS)
		return false;

	mSourceSounds[theSfxID].mBaseVolume = theBaseVolume;
	return true;
}

bool SoundManager::SetBasePan(unsigned int theSfxID, int theBasePan)
{
	if (theSfxID >= MAX_SOURCE_SOUNDS)
		return false;

	mSourceSounds[theSfxID].mBasePan = theBasePan;
	return true;
}

SoundInstance* SoundManager::GetSoundInstance(unsigned int theSfxID)
{
	if (theSfxID >= MAX_SOURCE_SOUNDS || mSourceSounds[theSfxID].mNumFrames == 0)
		return NULL;

	int aFreeChannel = FindFreeChannel();
	if (aFreeChannel < 0)
		return NULL;

	SoundInstance* anInstance = new SoundInstance(this, &mSourceSounds[theSfxID]);
	anInstance->SetBasePan(mSourceSounds[theSfxID].mBasePan);
	anInstance->SetBaseVolume(mSourceSounds[theSfxID].mBaseVolume);
	mPlayingSounds[aFreeChannel] = anInstance;
	return anInstance;
}

void SoundManager::ReleaseSounds()
{
	for (int i = 0; i < MAX_SOURCE_SOUNDS; i++)
		ReleaseSound(i);
}

void SoundManager::ReleaseChannels()
{
	for (int i = 0; i < MAX_CHANNELS; i++)
	{
		delete mPlayingSounds[i];
		mPlayingSounds[i] = NULL;
	}
}

void SoundManager::StopAllSounds()
{
	for (int i = 0; i < MAX_CHANNELS; i++)
		if (mPlayingSounds[i] != NULL)
		{
			bool isAutoRelease = mPlayingSounds[i]->mAutoRelease;
			mPlayingSounds[i]->Stop();
			mPlayingSounds[i]->mAutoRelease = isAutoRelease;
		}
}

void SoundManager::Render(float* theOutput, int theNumFrames)
{
	for (int i = 0; i < MAX_CHANNELS; i++)
		if (mPlayingSounds[i] != NULL && mPlayingSounds[i]->mPlaying)
			mPlayingSounds[i]->Render(theOutput, theNumFrames);
}

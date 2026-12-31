#include "MusicInterface.h"
#include "AudioDevice.h"
#include "../PakLib/PakInterface.h"
#include <libopenmpt/libopenmpt.h>
#include <libopenmpt/libopenmpt_ext.h>
#include <vorbis/vorbisfile.h>

using namespace Sexy;

static openmpt_module_ext_interface_interactive gInteractive;

MusicInfo::MusicInfo()
{
	mModuleExt = NULL;
	mModule = NULL;
	mVorbisFile = NULL;
	mFilePosition = 0;
	mPlaying = false;
	mPaused = false;
	mNoLoop = false;
	mLastOrder = -1;
	mFramesInOrder = 0;
	mVolume = 0.0;
	mVolumeAdd = 0.0;
	mVolumeCap = 1.0;
	mStopOnFade = false;
}

MusicInfo::~MusicInfo()
{
	if (mModuleExt != NULL)
		openmpt_module_ext_destroy(mModuleExt);

	if (mVorbisFile != NULL)
	{
		ov_clear(mVorbisFile);
		delete mVorbisFile;
	}
}

bool MusicInfo::Load(const std::string& theFileName)
{
	PFILE* aFile = p_fopen(theFileName.c_str(), "rb");
	if (aFile == NULL)
		return false;

	p_fseek(aFile, 0, SEEK_END);
	mFileData.resize(p_ftell(aFile));
	p_fseek(aFile, 0, SEEK_SET);
	bool success = p_fread(mFileData.data(), 1, mFileData.size(), aFile) == mFileData.size();
	p_fclose(aFile);
	if (!success)
		return false;

	if (theFileName.size() > 4 && StringToLower(theFileName.substr(theFileName.size() - 4)) == ".ogg")
	{
		// Decoded while it plays
		ov_callbacks aCallbacks;
		aCallbacks.read_func = [](void* theDest, size_t theSize, size_t theCount, void* theInfo) -> size_t
		{
			MusicInfo* anInfo = (MusicInfo*) theInfo;
			size_t aCount = min(theSize * theCount, anInfo->mFileData.size() - anInfo->mFilePosition);
			memcpy(theDest, anInfo->mFileData.data() + anInfo->mFilePosition, aCount);
			anInfo->mFilePosition += aCount;
			return aCount / theSize;
		};
		aCallbacks.seek_func = [](void* theInfo, ogg_int64_t theOffset, int theOrigin) -> int
		{
			MusicInfo* anInfo = (MusicInfo*) theInfo;
			if (theOrigin == SEEK_CUR)
				theOffset += anInfo->mFilePosition;
			else if (theOrigin == SEEK_END)
				theOffset += anInfo->mFileData.size();
			if (theOffset < 0 || theOffset > (ogg_int64_t) anInfo->mFileData.size())
				return -1;
			anInfo->mFilePosition = theOffset;
			return 0;
		};
		aCallbacks.close_func = NULL;
		aCallbacks.tell_func = [](void* theInfo) -> long
		{
			return ((MusicInfo*) theInfo)->mFilePosition;
		};

		mVorbisFile = new OggVorbis_File();
		if (ov_open_callbacks(this, mVorbisFile, NULL, 0, aCallbacks) < 0)
		{
			delete mVorbisFile;
			mVorbisFile = NULL;
			return false;
		}

		vorbis_info* anInfo = ov_info(mVorbisFile, -1);
		return anInfo->rate == AudioDevice::SAMPLE_RATE && anInfo->channels <= 2;
	}

	// Looking for an audible difference after a seek is slow, and the songs start at an order anyway
	openmpt_module_initial_ctl aCtls[] = {{"seek.sync_samples", "0"}, {NULL, NULL}};
	mModuleExt = openmpt_module_ext_create_from_memory(mFileData.data(), mFileData.size(), NULL, NULL, NULL, NULL, NULL, NULL, aCtls);
	mFileData = std::vector<uchar>();
	if (mModuleExt == NULL)
		return false;

	mModule = openmpt_module_ext_get_module(mModuleExt);
	openmpt_module_set_render_param(mModule, OPENMPT_MODULE_RENDER_INTERPOLATIONFILTER_LENGTH, 2);
	return openmpt_module_ext_get_interface(mModuleExt, LIBOPENMPT_EXT_C_INTERFACE_INTERACTIVE, &gInteractive, sizeof(gInteractive)) != 0;
}

int MusicInfo::Decode(float* theBuffer, int theNumFrames)
{
	if (mModule != NULL)
	{
		int aCount = (int) openmpt_module_read_interleaved_float_stereo(mModule, AudioDevice::SAMPLE_RATE, theNumFrames, theBuffer);

		int anOrder = openmpt_module_get_current_order(mModule);
		if (anOrder != mLastOrder)
		{
			mLastOrder = anOrder;
			mFramesInOrder = 0;
		}
		else
			mFramesInOrder += aCount;
		return aCount;
	}

	int aPosition = 0;
	int aLastChannel = ov_info(mVorbisFile, -1)->channels - 1;
	bool hasRestarted = false;
	while (aPosition < theNumFrames)
	{
		float** aSamples;
		int aStream;
		int aCount = ov_read_float(mVorbisFile, &aSamples, theNumFrames - aPosition, &aStream);
		if (aCount == 0 && !mNoLoop && !hasRestarted)
		{
			ov_pcm_seek(mVorbisFile, 0);
			hasRestarted = true;
			continue;
		}
		if (aCount <= 0)
			break;

		for (int i = 0; i < aCount; i++)
		{
			theBuffer[(aPosition + i) * 2] = aSamples[0][i];
			theBuffer[(aPosition + i) * 2 + 1] = aSamples[aLastChannel][i];
		}
		aPosition += aCount;
	}
	return aPosition;
}

MusicInterface::MusicInterface()
{
	mGlobalVolume = 1.0;
}

MusicInfo* MusicInterface::Find(int theSongId)
{
	MusicMap::iterator anItr = mMusicMap.find(theSongId);
	return anItr != mMusicMap.end() ? &anItr->second : NULL;
}

bool MusicInterface::LoadMusic(int theSongId, const std::string& theFileName)
{
	UnloadMusic(theSongId);
	if (!mMusicMap[theSongId].Load(theFileName))
	{
		mMusicMap.erase(theSongId);
		return false;
	}
	return true;
}

bool MusicInterface::IsModule(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	return anInfo != NULL && anInfo->IsModule();
}

void MusicInterface::SetPosition(MusicInfo* theInfo, int theOffset)
{
	if (theOffset == -1)
		return;

	if (theInfo->mModule != NULL)
	{
		openmpt_module_set_position_order_row(theInfo->mModule, LoWord(theOffset), HiWord(theOffset));
		theInfo->mLastOrder = LoWord(theOffset);
		theInfo->mFramesInOrder = 0;
	}
	else
		ov_pcm_seek(theInfo->mVorbisFile, theOffset);
}

void MusicInterface::PlayMusic(int theSongId, int theOffset, bool noLoop)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo == NULL)
		return;

	anInfo->mVolume = anInfo->mVolumeCap;
	anInfo->mVolumeAdd = 0.0;
	anInfo->mStopOnFade = noLoop;
	anInfo->mNoLoop = noLoop;
	anInfo->mPlaying = true;
	anInfo->mPaused = false;
	if (anInfo->mModule != NULL)
		openmpt_module_set_repeat_count(anInfo->mModule, noLoop ? 0 : -1);
	SetPosition(anInfo, theOffset);
}

void MusicInterface::StopMusic(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo == NULL)
		return;

	anInfo->mVolume = 0.0;
	anInfo->mPlaying = false;
	anInfo->mPaused = false;
}

void MusicInterface::StopAllMusic()
{
	for (MusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
		StopMusic(anItr->first);
}

void MusicInterface::UnloadMusic(int theSongId)
{
	mMusicMap.erase(theSongId);
}

void MusicInterface::UnloadAllMusic()
{
	mMusicMap.clear();
}

void MusicInterface::PauseMusic(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo != NULL && anInfo->mPlaying)
		anInfo->mPaused = true;
}

void MusicInterface::ResumeMusic(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo != NULL)
		anInfo->mPaused = false;
}

void MusicInterface::PauseAllMusic()
{
	for (MusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
		PauseMusic(anItr->first);
}

void MusicInterface::ResumeAllMusic()
{
	for (MusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
		ResumeMusic(anItr->first);
}

void MusicInterface::FadeIn(int theSongId, int theOffset, double theSpeed, bool noLoop)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo == NULL)
		return;

	double aVolume = anInfo->mVolume;
	PlayMusic(theSongId, theOffset, noLoop);
	anInfo->mVolume = aVolume;
	anInfo->mVolumeAdd = theSpeed;
}

void MusicInterface::FadeOut(int theSongId, bool stopSong, double theSpeed)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo == NULL)
		return;

	if (anInfo->mVolume != 0.0)
		anInfo->mVolumeAdd = -theSpeed;
	anInfo->mStopOnFade = stopSong;
}

void MusicInterface::FadeOutAll(bool stopSong, double theSpeed)
{
	for (MusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
	{
		anItr->second.mVolumeAdd = -theSpeed;
		anItr->second.mStopOnFade = stopSong;
	}
}

void MusicInterface::SetVolume(double theVolume)
{
	mGlobalVolume = theVolume;
}

void MusicInterface::SetSongVolume(int theSongId, double theVolume)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo != NULL)
		anInfo->mVolume = theVolume;
}

void MusicInterface::SetSongMaxVolume(int theSongId, double theMaxVolume)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo != NULL)
	{
		anInfo->mVolumeCap = theMaxVolume;
		anInfo->mVolume = min(anInfo->mVolume, theMaxVolume);
	}
}

bool MusicInterface::IsPlaying(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	return anInfo != NULL && anInfo->mPlaying && !anInfo->mPaused;
}

void MusicInterface::Update()
{
	for (MusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
	{
		MusicInfo* anInfo = &anItr->second;
		if (anInfo->mVolumeAdd == 0.0)
			continue;

		anInfo->mVolume += anInfo->mVolumeAdd;
		if (anInfo->mVolume > anInfo->mVolumeCap)
		{
			anInfo->mVolume = anInfo->mVolumeCap;
			anInfo->mVolumeAdd = 0.0;
		}
		else if (anInfo->mVolume < 0.0)
		{
			anInfo->mVolume = 0.0;
			anInfo->mVolumeAdd = 0.0;
			if (anInfo->mStopOnFade)
				anInfo->mPlaying = false;
		}
	}
}

void MusicInterface::Render(float* theOutput, int theNumFrames)
{
	float aBuffer[512];
	while (theNumFrames > 0)
	{
		// All songs advance together in small steps, which keeps the layers of the game music in sync
		int aCount = min(theNumFrames, (int) (sizeof(aBuffer) / sizeof(float) / 2));
		for (MusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
		{
			MusicInfo* anInfo = &anItr->second;
			if (!anInfo->mPlaying || anInfo->mPaused)
				continue;

			int aNumDecoded = anInfo->Decode(aBuffer, aCount);
			if (aNumDecoded < aCount)
				anInfo->mPlaying = false;

			float aGain = (float) (max(anInfo->mVolume, 0.0) * mGlobalVolume);
			if (aGain > 0.0f)
				for (int i = 0; i < aNumDecoded * 2; i++)
					theOutput[i] += aBuffer[i] * aGain;
		}
		theOutput += aCount * 2;
		theNumFrames -= aCount;
	}
}

int MusicInterface::GetMusicPosition(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo == NULL)
		return 0;

	if (anInfo->mModule != NULL)
		return MakeLong(openmpt_module_get_current_order(anInfo->mModule), openmpt_module_get_current_row(anInfo->mModule));
	return (int) ov_pcm_tell(anInfo->mVorbisFile);
}

uint32_t MusicInterface::GetMusicOrder(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo == NULL || anInfo->mModule == NULL)
		return (uint32_t) -1;

	return MakeLong(openmpt_module_get_current_order(anInfo->mModule), openmpt_module_get_current_row(anInfo->mModule) * 4);
}

void MusicInterface::SetTrackMuted(int theSongId, int theTrack, bool isMuted)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo != NULL && anInfo->mModule != NULL && theTrack < openmpt_module_get_num_channels(anInfo->mModule))
		gInteractive.set_channel_mute_status(anInfo->mModuleExt, theTrack, isMuted);
}

int MusicInterface::GetNumTracks(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	return (anInfo != NULL && anInfo->mModule != NULL) ? openmpt_module_get_num_channels(anInfo->mModule) : 0;
}

int MusicInterface::GetBPM(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	return (anInfo != NULL && anInfo->mModule != NULL) ? (int) openmpt_module_get_current_tempo2(anInfo->mModule) : 0;
}

void MusicInterface::SetBPM(int theSongId, int theBPM)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo != NULL && anInfo->mModule != NULL && GetBPM(theSongId) != theBPM)
		gInteractive.set_current_tempo(anInfo->mModuleExt, theBPM);
}

int MusicInterface::GetModSpeed(int theSongId)
{
	MusicInfo* anInfo = Find(theSongId);
	return (anInfo != NULL && anInfo->mModule != NULL) ? openmpt_module_get_current_speed(anInfo->mModule) : 0;
}

void MusicInterface::SetModSpeed(int theSongId, int theSpeed)
{
	MusicInfo* anInfo = Find(theSongId);
	if (anInfo != NULL && anInfo->mModule != NULL && GetModSpeed(theSongId) != theSpeed)
		gInteractive.set_current_speed(anInfo->mModuleExt, theSpeed);
}

void MusicInterface::JumpToOrder(int theSongId, int theOrder, int theSongToFollow)
{
	MusicInfo* anInfo = Find(theSongId);
	MusicInfo* aSongToFollow = Find(theSongToFollow);
	if (anInfo == NULL || aSongToFollow == NULL || anInfo->mModule == NULL)
		return;

	SetPosition(anInfo, theOrder);

	float aBuffer[512];
	int aNumFrames = min(aSongToFollow->mFramesInOrder, AudioDevice::SAMPLE_RATE / 4);
	while (aNumFrames > 0)
	{
		int aCount = min(aNumFrames, 256);
		anInfo->Decode(aBuffer, aCount);
		aNumFrames -= aCount;
	}
}

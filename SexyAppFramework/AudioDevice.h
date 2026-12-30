#ifndef __AUDIODEVICE_H__
#define __AUDIODEVICE_H__

#include "Common.h"

namespace Sexy
{

class SoundManager;
class MusicInterface;

// Mixes the sounds and the music and hands the result to SDL. This happens in Update(), so
// no game code ever runs on SDL's audio thread.
class AudioDevice
{
public:
	enum { SAMPLE_RATE = 44100 };

protected:
	SDL_AudioDeviceID		mDevice;
	int						mDeviceFrames;	// frames that the device takes at once

public:
	AudioDevice();
	~AudioDevice();

	// Fills the queue up to that length
	void					Update(SoundManager* theSoundManager, MusicInterface* theMusicInterface, int theQueueMilliseconds);
};

}

#endif //__AUDIODEVICE_H__

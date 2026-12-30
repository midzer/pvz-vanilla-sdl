#include "AudioDevice.h"
#include "SoundManager.h"
#include "MusicInterface.h"

using namespace Sexy;

AudioDevice::AudioDevice()
{
	mDevice = 0;
	mDeviceFrames = 0;

	if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
	{
		SDL_Log("No audio: %s", SDL_GetError());
		return;
	}

	SDL_AudioSpec aSpec, aRealSpec;
	SDL_zero(aSpec);
	aSpec.freq = SAMPLE_RATE;
	aSpec.format = AUDIO_S16SYS;
	aSpec.channels = 2;
	aSpec.samples = 1024;
	mDevice = SDL_OpenAudioDevice(NULL, 0, &aSpec, &aRealSpec, 0);
	if (mDevice == 0)
	{
		SDL_Log("No audio: %s", SDL_GetError());
		return;
	}

	mDeviceFrames = aRealSpec.samples;
	SDL_PauseAudioDevice(mDevice, 0);
}

AudioDevice::~AudioDevice()
{
	if (mDevice != 0)
		SDL_CloseAudioDevice(mDevice);
}

void AudioDevice::Update(SoundManager* theSoundManager, MusicInterface* theMusicInterface, int theQueueMilliseconds)
{
	const int CHUNK_FRAMES = 256;
	const int FRAME_SIZE = 2 * sizeof(int16_t);

	int aMissing;
	if (mDevice != 0)
		aMissing = SAMPLE_RATE * theQueueMilliseconds / 1000 + mDeviceFrames - (int) SDL_GetQueuedAudioSize(mDevice) / FRAME_SIZE;
	else
	{
		// Without a device the sounds must still come to their end
		static uint32_t aLastTick = SDL_GetTicks();
		uint32_t aTick = SDL_GetTicks();
		aMissing = min((int) (aTick - aLastTick), 200) * SAMPLE_RATE / 1000;
		if (aMissing >= CHUNK_FRAMES)
			aLastTick = aTick;
	}

	float aMixBuffer[CHUNK_FRAMES * 2];
	int16_t anOutput[CHUNK_FRAMES * 2];
	while (aMissing >= CHUNK_FRAMES)
	{
		memset(aMixBuffer, 0, sizeof(aMixBuffer));
		theMusicInterface->Render(aMixBuffer, CHUNK_FRAMES);
		theSoundManager->Render(aMixBuffer, CHUNK_FRAMES);

		for (int i = 0; i < CHUNK_FRAMES * 2; i++)
			anOutput[i] = (int16_t) (max(-1.0f, min(1.0f, aMixBuffer[i])) * 32767.0f);

		if (mDevice != 0)
			SDL_QueueAudio(mDevice, anOutput, sizeof(anOutput));
		aMissing -= CHUNK_FRAMES;
	}
}

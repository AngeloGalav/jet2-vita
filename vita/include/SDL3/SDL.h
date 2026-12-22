/* The slice of SDL3 the host's sound.cpp asks for, over the Vita's audio out (vita/src/audio_vita.cpp). The window,
   the pads and the renderer never ask: sdlwindow.cpp and pads.cpp are not built here. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t SDL_AudioDeviceID;
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK ((SDL_AudioDeviceID)0xFFFFFFFEu)

typedef uint16_t SDL_AudioFormat;
#define SDL_AUDIO_F32 0x8008u   // (the host's mix: the console's 24 bits kept whole)

typedef struct SDL_AudioSpec {
	SDL_AudioFormat format;
	int channels;
	int freq;
} SDL_AudioSpec;

typedef struct SDL_AudioStream SDL_AudioStream;

#define SDL_INIT_AUDIO 0x00000010u

bool SDL_InitSubSystem(uint32_t flags);
const char * SDL_GetError(void);
bool SDL_GetAudioDeviceFormat(SDL_AudioDeviceID device, SDL_AudioSpec * spec, int * min_frame_size);
SDL_AudioStream * SDL_OpenAudioDeviceStream(SDL_AudioDeviceID device, const SDL_AudioSpec * spec, void (*callback)(void *, SDL_AudioStream *, int), void * userdata);
bool SDL_ResumeAudioStreamDevice(SDL_AudioStream * stream);
int SDL_GetAudioStreamQueued(SDL_AudioStream * stream);
bool SDL_PutAudioStreamData(SDL_AudioStream * stream, const void * buf, int len);
void SDL_DestroyAudioStream(SDL_AudioStream * stream);

#ifdef __cplusplus
}
#endif

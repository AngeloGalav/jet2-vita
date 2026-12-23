// SDL3's audio surface (vita/include/SDL3/SDL.h) over the Vita's main audio out. The mixer thread of sound.cpp
// pushes blocks of 32-bit float, however many channels it made them for, and watches SDL_GetAudioStreamQueued the way
// it watches a real device's; a thread of ours drains that queue at the device's own pace — sceAudioOutOutput returns
// when the frame is played — folding to the two channels the Vita's speakers carry and to the 16 bits it takes.
#include <SDL3/SDL.h>

#include <psp2/audioout.h>

#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// The frame the device is fed at a time: 256 of 48000 is 5.3 ms, the shortest the port is comfortable with.
#define FRAME_COUNT 256
// A quarter of a second of the widest mix, in the format it arrives: what the mixer may have queued at its depth.
// (a power of two, for the ring's wrap)
#define RING_BYTES (1 << 19)
#define RING_MASK (RING_BYTES - 1)

struct SDL_AudioStream {
	int port;
	int channels;
	unsigned char * ring;         // float samples, `channels` interleaved, as the mixer wrote them
	size_t head, tail;            // bytes; what is queued is tail - head
	volatile int running;
	pthread_t thread;
	pthread_mutex_t lock;
};

static const char * s_error = "";

extern "C" {

bool SDL_InitSubSystem(uint32_t) {
	return true;
}

const char * SDL_GetError(void) {
	return s_error;
}

bool SDL_GetAudioDeviceFormat(SDL_AudioDeviceID, SDL_AudioSpec * spec, int * min_frame_size) {
	if (spec) *spec = SDL_AudioSpec { SDL_AUDIO_F32, 2, 48000 };
	if (min_frame_size) *min_frame_size = FRAME_COUNT * 2 * sizeof(float);
	return true;
}

// One frame's worth: fold `channels` floats to the two the port takes, and to the 16 bits it takes them in.
static void Fold(short * out, const float * in, int frames, int channels) {
	for (int i = 0; i < frames; i++) {
		const float * s = in + (size_t)i * channels;
		float l = s[0], r = s[1];
		if (channels >= 6) {   // FL FR FC LFE BL BR: the centre and the rears at seven tenths
			l += 0.7f * s[2] + 0.7f * s[4];
			r += 0.7f * s[2] + 0.7f * s[5];
			if (channels >= 8) l += 0.7f * s[6], r += 0.7f * s[7];
		}
		for (int c = 0; c < 2; c++) {
			float v = c ? r : l;
			v = v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v;
			*out++ = (short)(v * 32767.0f);
		}
	}
}

static void * AudioThread(void * arg) {
	SDL_AudioStream * s = (SDL_AudioStream *)arg;
	short frame[FRAME_COUNT * 2];
	size_t frameBytes = (size_t)FRAME_COUNT * s->channels * sizeof(float);
	unsigned char * pull = (unsigned char *)malloc(frameBytes);
	while (s->running) {
		int have = 0;
		pthread_mutex_lock(&s->lock);
		have = (int)(s->tail - s->head);
		if ((size_t)have > frameBytes) have = (int)frameBytes;
		for (int got = 0; got < have;) {
			size_t at = s->head & RING_MASK, run = RING_BYTES - at;
			if (run > (size_t)(have - got)) run = have - got;   // (what is left: past the wrap it is not all of it)
			memcpy(pull + got, s->ring + at, run);
			s->head += run;
			got += (int)run;
		}
		pthread_mutex_unlock(&s->lock);
		memset(frame, 0, sizeof frame);
		if (have) Fold(frame, (const float *)pull, (int)(have / (s->channels * sizeof(float))), s->channels);
		sceAudioOutOutput(s->port, frame);   // (returns when the frame has been played: it paces this loop)
	}
	free(pull);
	return nullptr;
}

SDL_AudioStream * SDL_OpenAudioDeviceStream(SDL_AudioDeviceID, const SDL_AudioSpec * spec, void (*)(void *, SDL_AudioStream *, int), void *) {
	SDL_AudioStream * s = (SDL_AudioStream *)calloc(1, sizeof *s);
	if (!s) { s_error = "out of memory"; return nullptr; }
	s->channels = spec->channels < 2 ? 2 : spec->channels > 8 ? 8 : spec->channels;
	s->ring = (unsigned char *)malloc(RING_BYTES);
	if (!s->ring) { free(s); s_error = "out of memory"; return nullptr; }
	s->port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, FRAME_COUNT, spec->freq, SCE_AUDIO_OUT_MODE_STEREO);
	if (s->port < 0) { free(s->ring); free(s); s_error = "no audio out"; return nullptr; }
	int vol[2] = { 0x8000, 0x8000 };
	sceAudioOutSetVolume(s->port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
	pthread_mutex_init(&s->lock, nullptr);
	return s;
}

bool SDL_ResumeAudioStreamDevice(SDL_AudioStream * s) {
	s->running = 1;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setstacksize(&attr, 0x20000);
	return pthread_create(&s->thread, &attr, AudioThread, s) == 0;
}

int SDL_GetAudioStreamQueued(SDL_AudioStream * s) {
	pthread_mutex_lock(&s->lock);
	int queued = (int)(s->tail - s->head);
	pthread_mutex_unlock(&s->lock);
	return queued;
}

bool SDL_PutAudioStreamData(SDL_AudioStream * s, const void * buf, int len) {
	const unsigned char * p = (const unsigned char *)buf;
	pthread_mutex_lock(&s->lock);
	if (s->tail - s->head + (size_t)len > RING_BYTES)   // (the mixer outran the device: drop the oldest, keep the new)
		s->head = s->tail - RING_BYTES + len;
	for (int put = 0; put < len;) {
		size_t at = s->tail & RING_MASK, run = RING_BYTES - at;
		if (run > (size_t)(len - put)) run = len - put;
		memcpy(s->ring + at, p + put, run);
		s->tail += run;
		put += (int)run;
	}
	pthread_mutex_unlock(&s->lock);
	return true;
}

void SDL_DestroyAudioStream(SDL_AudioStream * s) {
	if (!s) return;
	s->running = 0;
	pthread_join(s->thread, nullptr);
	sceAudioOutReleasePort(s->port);
	pthread_mutex_destroy(&s->lock);
	free(s->ring);
	free(s);
}

}

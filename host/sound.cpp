// DirectSound as the Xbox has it, on a model of the console's sound chip (the MCPX) that feeds waveOut:
//
//   voices -> mix bins -> the global processor running the game's effects image -> the stereo downmix -> the device
//
// The voice processor mixes every playing buffer into 32 bins of 32 samples a frame (1500 frames a second), with the
// volume, pitch, headroom and 3D mathematics of DirectSound 4134 (Jet2Decomp/src/XDK/DSound). The global processor is a
// DSP56300 (dsp56300.h) that runs dsstdfx.bin, the program the game downloads: its reverb, its crosstalk and mixing
// stages, whatever it holds, instruction by instruction. The six speaker bins it leaves are folded to stereo with
// the encode processor's weights (AC3Dolby6.asm).
//
// A buffer's play cursor is where the mixer is, which the streaming code (CRI's ADX) writes behind.
#include <windows.h>
#include <mmsystem.h>
#include <process.h>
#include <math.h>
#include <float.h>
#include <string.h>
#include <stdio.h>
#include <stddef.h>
#include <algorithm>
#include <vector>
#include "host.h"
#include "dsp56300.h"
#include "video.h"

namespace {

constexpr int RATE = 48000, FRAME = 32, FRAMES_A_BLOCK = 15, BLOCK = FRAME * FRAMES_A_BLOCK, BLOCKS = 16, FIRST_DEPTH = 6;
// (BLOCKS blocks of 10 ms are made ready, of which the first FIRST_DEPTH are in use: a run dry of the device (a mix that
// took longer than the blocks queued, on a slow or busy processor) deepens the queue by two blocks, to all of them.)
constexpr WORD XBOX_ADPCM = 0x0069;
constexpr DWORD CTRL3D = 0x10, SUBMIX = 0x00082000;
constexpr int BINS = 32, BIN_I3DL2 = 10, BIN_SUBMIX = 31;
constexpr LONG VOLUME_MIN = -10000, PITCH_MIN = -0x7FFF, PITCH_MAX = 0x1FFF;
constexpr DWORD MODE_DISABLE = 2;
constexpr int HRTF_FADE = 128;  // samples a change of direction fades over
// what a 3D calculation covers (the masks of dsapi.cpp)
constexpr DWORD CALC_NORMPOS = 1, CALC_LEFTRIGHT = 2, CALC_DISTANCE = 4, CALC_DIRECTION = 8, CALC_CONE = 0x10,
	CALC_FRONTREAR = 0x20, CALC_DOPPLER = 0x40, CALC_I3DL2SOURCE = 0x80, CALC_I3DL2LISTENER = 0x100;
constexpr DWORD CALC_POSITION = 0xFF;

struct Vector3 {
	float x = 0, y = 0, z = 0;
};

// The Xbox DirectSound layouts.
struct Buffer3DParameters {
	DWORD size;
	Vector3 position, velocity;
	DWORD insideConeAngle, outsideConeAngle;
	Vector3 coneOrientation;
	LONG coneOutsideVolume;
	float minDistance, maxDistance;
	DWORD mode;
	float distanceFactor, rolloffFactor, dopplerFactor;
};

struct Listener3DParameters {
	DWORD size;
	Vector3 position, velocity, orientFront, orientTop;
	float distanceFactor, rolloffFactor, dopplerFactor;
};

struct I3dl2Listener {
	LONG room, roomHF;
	float roomRolloffFactor, decayTime, decayHFRatio;
	LONG reflections;
	float reflectionsDelay;
	LONG reverb;
	float reverbDelay, diffusion, density, hfReference;
};

struct I3dl2Buffer {
	LONG direct, directHF, room, roomHF;
	float roomRolloffFactor;
	LONG obstructionHF;
	float obstructionLFRatio;
	LONG occlusionHF;
	float occlusionLFRatio;
};

static_assert(sizeof(Buffer3DParameters) == 0x4C);
static_assert(sizeof(Listener3DParameters) == 0x40);
static_assert(sizeof(I3dl2Listener) == 0x30);
static_assert(sizeof(I3dl2Buffer) == 0x24);

// The state of the I3DL2 reverb in the effects image (DSFX_I3DL2REVERB_PARAMS).
struct ReverbParams {
	DWORD scratchOffset, scratchLength, yMemoryOffset, yMemoryLength, flags;
	DWORD inMixbins[2], outMixbins[35];
	struct { DWORD base, length; } delayLines[14];
	DWORD reflectionsInputDelay[5], shortReverbInputDelay, longReverbInputDelay[8];
	DWORD reflectionsFeedbackDelay[4], longReverbFeedbackDelay;
	DWORD shortReverbInputGain[8], longReverbInputGain, longReverbCrossfeedGain;
	DWORD reflectionsOutputGain[4], shortReverbOutputGain, longReverbOutputGain, channelCount;
	struct { DWORD delay, coefficients[2]; } iir[10];
};
static_assert(sizeof(ReverbParams) == 0x220);
static_assert(offsetof(ReverbParams, reflectionsInputDelay) == 0x118);

struct HrtfFilter {
	BYTE coefficients[31];
	BYTE delay;
};

// The Xbox 4134 HRTF impulse responses and lookup table used by DirectSound. A coefficient is a sign and seven bits
// of magnitude, in 128ths.
const HrtfFilter s_hrtfFilters[] = {
#include "../Jet2Decomp/src/XDK/DSound/hrtffull.flt"
};
const WORD s_hrtfFilterIndex[61][31] = {
#include "../Jet2Decomp/src/XDK/DSound/hrtffull.idx"
};
static_assert(sizeof(s_hrtfFilters) / sizeof(*s_hrtfFilters) == 2222);
// The filter of a 3D buffer whose 3D is disabled (mcpvoice.cpp).
const HrtfFilter s_hrtfDisabled = { { 0x00, 0x55, 0x55, 0x9F, 0x22, 0x41, 0x06, 0xA4, 0x11, 0x27, 0xAA, 0xB2, 0x2D, 0x2D, 0x09, 0x0D,
	0x92, 0x96, 0x13, 0x0B, 0x9B, 0x81, 0x0D, 0x91, 0x07, 0x16, 0x05, 0x05, 0x06, 0x06, 0x02 }, 0 };

// DSBUFFERDESC and DSMIXBINS as the game has them: its units are packed by 4 (flags_game), so on x64 a pointer
// follows the words directly, where the default packing would put it four bytes further on.
#pragma pack(push, 4)
struct MixBinVolumePair {
	DWORD bin;
	LONG volume;
};
struct MixBins {
	DWORD count;
	const MixBinVolumePair * pairs;
};
struct BufferDesc {
	DWORD size, flags, bytes;
	const WAVEFORMATEX * format;
	const MixBins * mixBins;
	DWORD inputMixBin;
};
#pragma pack(pop)

// One ear's filter as the mixer uses it.
struct HrtfEar {
	float taps[31] = {};
	int delay = 0;
};

struct HrtfPair {
	const HrtfFilter * left = nullptr;
	const HrtfFilter * right = nullptr;
};

constexpr int SINC_PHASES = 512, HISTORY = 512;  // the resampler's phases; the frames a voice keeps for it (a power of two)

struct Buffer {
	LONG refs = 1;
	BYTE * data = nullptr;
	DWORD bytes = 0;
	std::vector<BYTE> owned;
	DWORD flags = 0;
	WORD tag = 1, channels = 1, bits = 16;
	DWORD rate = RATE;
	DWORD loopStart = 0, loopLength = 0;
	bool playing = false, looping = false;

	// the settings (CDirectSoundVoiceSettings)
	LONG pitch = 0, volume = 0;  // the volume less the headroom
	DWORD headroom = 0;
	DWORD mixBinCount = 0;
	BYTE mixBins[8] = {};
	LONG mixBinVolumes[BINS] = {};
	Buffer3DParameters params3D;
	I3dl2Buffer i3dl2;
	DWORD parameterMask = 0;

	// what the 3D calculations left (HRTFSOURCE, HRTFVOICEDATA, I3DL2SOURCE)
	Vector3 normPos;
	double magPos = 0;
	float azimuth = 0, elevation = 0, thetaS = 0;
	LONG distanceVolume = 0, coneVolume = 0, frontVolume = 0, rearVolume = 0, dopplerPitch = 0;
	HrtfPair filterPair;
	LONG sourceDirect = 0, sourceDirectHF = 0, sourceRoom = 0, sourceRoomHF = 0;
	int directIir = 0, reverbIir = 0;
	DWORD mode3D = 0;

	// the voice's registers
	WORD volumeRegisters[8] = {};
	LONG pitchRegister = 0;
	HrtfEar ears[2], previousEars[2];
	int hrtfFade = 0;  // samples of the cross-fade from the previous filters left
	bool hrtfLoaded = false;
	bool hrtfFlat = false;  // loaded with the HRTF off: each ear's level and delay alone

	// the voice's state
	long long cursor = 0;  // the frame the play cursor is at
	double fraction = 0;
	long long ahead = 0;   // the next frame the resampler takes
	// the frames the resampler has taken, by the count of frames taken (the ring keeps the last HISTORY of them); the
	// frame at the play cursor is the one taken as number `at`
	float history[2][HISTORY] = {};
	long long taken = 0, at = 0;
	bool primed = false;
	float gains[8] = {};
	bool gainsSet = false;
	float hrtfHistory[128] = {};
	DWORD hrtfWrite = 0;
	float directState = 0, reverbState = 0;
	// the ADPCM block decoded last
	long long block = -1;
	SHORT decoded[64][2];
};

CRITICAL_SECTION s_lock;
std::vector<Buffer *> s_buffers;
bool s_started;

// The callers waiting for the lock: the mixer lets them have it before its next frame (a critical section is not
// fair: the thread that leaves it has it again before the one waiting has woken). The mixer holds it for a frame's
// voices only (see Frame): the game's thread, which takes it for every sound call, is not kept for milliseconds.
volatile LONG s_waiting;

struct Locked {
	Locked() {
		InterlockedIncrement(&s_waiting);
		EnterCriticalSection(&s_lock);
		InterlockedDecrement(&s_waiting);
	}
	~Locked() { LeaveCriticalSection(&s_lock); }
};

// The listener (DS3DLISTENERPARAMS and CHrtfListener).
Listener3DParameters s_listener = { sizeof(Listener3DParameters), {}, {}, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, 1.0f, 1.0f, 1.0f };
I3dl2Listener s_listenerI3dl2 = { -1000, -100, 0.0f, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100.0f, 100.0f, 5000.0f };
DWORD s_listenerMask;
Vector3 s_listenerRight = { 1.0f, 0.0f, 0.0f };

// ---------------------------------------------------------------- the global processor

constexpr DWORD COMMAND_BLOCK = 2048, IMAGE_CODE = COMMAND_BLOCK + 24, PROCESS_FRAME = 0x171, STATE_BASE = 0x80;
constexpr DWORD SCRATCH_IMAGE = 0x8000, SCRATCH_DELAYS = 0xC000, NOT_USED = 0xFFFFFFFF;
constexpr uint64_t FRAME_BUDGET = 400000;  // instructions: the hardware's frame is $19E10 cycles

Dsp56300 * s_gp;
bool s_gpLoaded, s_gpFailed;
DWORD s_codeLength;
struct EffectMap {
	DWORD stateWord, stateBytes, scratchState;  // where its state is in X memory and in the scratch image
};
std::vector<EffectMap> s_effects;
DWORD s_reverbIndex = NOT_USED, s_crosstalkIndex = NOT_USED;
// deferred state: the range of the scratch image SetEffectData wrote and CommitChanges will send
DWORD s_lowestScratchOffset = SCRATCH_IMAGE, s_stateSizeToCommit;
struct StateLoad {
	bool pending = false;
	DWORD word = 0, scratch = 0, words = 0;
} s_stateLoad;
ReverbParams s_reverb;
// DSEFFECTIMAGEDESC, as DownloadEffectsImage hands it back
struct EffectImageMap {
	void * codeSegment;
	DWORD codeSize;
	void * stateSegment;
	DWORD stateSize;
	void * yMemorySegment;
	DWORD yMemorySize;
	void * scratchSegment;
	DWORD scratchSize;
};
struct EffectImageDesc {
	DWORD effectCount, totalScratchSize;
	EffectImageMap maps[64];
} s_imageDesc;

// The cipher of the effects image (cipher.cpp): a shift register seeded with the library's key.
uint64_t s_shiftRegister;

void Lfsr(uint64_t seed, void * contents, int length) {
	if (seed) s_shiftRegister = seed;
	s_shiftRegister = ((((s_shiftRegister >> 63) ^ (s_shiftRegister >> 3) ^ (s_shiftRegister >> 2) ^ s_shiftRegister) & 1) << 63) |
		(s_shiftRegister >> 1);
	if (contents) memcpy(contents, &s_shiftRegister, length);
}

void GenerateKey(BYTE * key) {
	Lfsr(0x7fa49bca49de12baULL, nullptr, 0);
	for (int i = 0; i < 80; i++) Lfsr(0, key, 8);
}

void Decode(const BYTE * key, BYTE * data, DWORD size) {
	BYTE privateKey[8], devKey[8];
	GenerateKey(privateKey);
	memcpy(devKey, key, 8);
	uint64_t seed;
	memcpy(&seed, privateKey, 8);
	Lfsr(seed, nullptr, 0);
	for (DWORD i = 0; i < size; i++) {
		BYTE temp = (BYTE)(data[i] - privateKey[i % 8] * devKey[i % 8]), temp2;
		Lfsr(0, &temp2, 1);
		data[i] = temp2 ^ temp ^ privateKey[i % 8];
	}
}

// The global processor has a lock of its own, taken after the mixer's where both are held: the mixer runs a frame's
// effects, which is most of its time, without keeping the game from its buffers.
struct ProcessorLock {
	CRITICAL_SECTION section;
	ProcessorLock() { InitializeCriticalSection(&section); }
} s_gpLock;

struct ProcessorLocked {
	ProcessorLocked() { EnterCriticalSection(&s_gpLock.section); }
	~ProcessorLocked() { LeaveCriticalSection(&s_gpLock.section); }
};

DWORD ScratchWord(DWORD at) {
	DWORD v;
	memcpy(&v, &s_gp->scratch[at], 4);
	return v;
}

// What the default program does between frames when the command block asks (ServiceHost of DefaultExec.asm): a
// range of the state in the scratch image goes to X memory.
void ServiceStateLoad() {
	ProcessorLocked processor;
	if (!s_stateLoad.pending) return;
	s_stateLoad.pending = false;
	for (DWORD i = 0; i < s_stateLoad.words; i++) {
		DWORD at = s_stateLoad.scratch + i * 4;
		if (at + 4 > SCRATCH_IMAGE) break;
		s_gp->WriteX(STATE_BASE + s_stateLoad.word + i, ScratchWord(at));
	}
}

// CMcpxGPDspManager::CommitChanges
void CommitEffectChanges() {
	ProcessorLocked processor;
	if (s_lowestScratchOffset == SCRATCH_IMAGE || !s_stateSizeToCommit) return;
	ServiceStateLoad();  // the original waits for the processor to take the command before
	s_stateLoad.pending = true;
	s_stateLoad.word = s_lowestScratchOffset / 4 - (s_codeLength + 6) - COMMAND_BLOCK / 4;
	s_stateLoad.scratch = s_lowestScratchOffset;
	s_stateLoad.words = s_stateSizeToCommit / 4;
	s_lowestScratchOffset = SCRATCH_IMAGE;
	s_stateSizeToCommit = 0;
}

bool EffectRange(DWORD index, DWORD offset, DWORD bytes) {
	return s_gpLoaded && index < s_effects.size() && !(offset & 3) && !(bytes & 3) && offset + bytes <= s_effects[index].stateBytes;
}

// CMcpxGPDspManager::GetEffectData: the effect's state as the processor has it now
bool GetEffectData(DWORD index, DWORD offset, void * data, DWORD bytes) {
	ProcessorLocked processor;
	if (!EffectRange(index, offset, bytes)) return false;
	for (DWORD i = 0; i < bytes / 4; i++) {
		DWORD v = s_gp->ReadX(s_effects[index].stateWord + offset / 4 + i);
		memcpy((BYTE *)data + i * 4, &v, 4);
	}
	return true;
}

// CMcpxGPDspManager::SetEffectData: into the scratch image, and at once into X memory unless deferred
bool SetEffectData(DWORD index, DWORD offset, const void * data, DWORD bytes, bool deferred) {
	ProcessorLocked processor;
	if (!EffectRange(index, offset, bytes)) return false;
	DWORD scratchOffset = s_effects[index].scratchState + offset;
	if (scratchOffset + bytes <= SCRATCH_IMAGE) memcpy(&s_gp->scratch[scratchOffset], data, bytes);
	if (deferred) {
		// sparse updates commit as one block, whatever lies between them sent with them
		DWORD size = bytes;
		if (s_lowestScratchOffset != SCRATCH_IMAGE) {
			if (s_lowestScratchOffset + s_stateSizeToCommit < scratchOffset)
				size += scratchOffset - (s_lowestScratchOffset + s_stateSizeToCommit);
			else if (s_lowestScratchOffset > scratchOffset + size)
				size += s_lowestScratchOffset - (scratchOffset + size);
		}
		s_lowestScratchOffset = std::min(s_lowestScratchOffset, scratchOffset);
		s_stateSizeToCommit += size;
	} else {
		for (DWORD i = 0; i < bytes / 4; i++) {
			DWORD v;
			memcpy(&v, (const BYTE *)data + i * 4, 4);
			s_gp->WriteX(s_effects[index].stateWord + offset / 4 + i, v);
		}
	}
	return true;
}

// CMcpxGPDspManager::DownloadEffectsImage: the image to the scratch memory, its effects' code decoded with their
// keys, then code and state loaded as the default program loads them.
bool DownloadImage(const BYTE * image, DWORD size) {
	ProcessorLocked processor;
	if (size <= IMAGE_CODE || size > SCRATCH_IMAGE) return false;
	DWORD command[6];
	memcpy(command, image + COMMAND_BLOCK, sizeof command);
	DWORD codeLength = command[1], stateLength = command[3];
	uint64_t descriptorAt = (uint64_t)IMAGE_CODE + ((uint64_t)codeLength + stateLength) * 4;
	if (descriptorAt + 8 > size) return false;
	std::vector<BYTE> copy(image, image + size);
	DWORD count, totalScratch;
	memcpy(&count, &copy[descriptorAt], 4);
	memcpy(&totalScratch, &copy[descriptorAt + 4], 4);
	if (!count || count > 64 || descriptorAt + 8 + (uint64_t)count * 40 > size || totalScratch > (64u << 20)) return false;
	DWORD maps[64][8];
	memcpy(maps, &copy[descriptorAt + 8], count * 32);
	BYTE * keys = &copy[descriptorAt + 8 + count * 32];
	BYTE key[8];
	GenerateKey(key);
	Decode(key, keys, 8 * count);
	DWORD codeAt = IMAGE_CODE;
	for (DWORD i = 0; i < count; i++) {
		if (codeAt + maps[i][1] > IMAGE_CODE + codeLength * 4) return false;
		Decode(keys + 8 * i, &copy[codeAt], maps[i][1]);
		codeAt += maps[i][1];
	}
	if (PROCESS_FRAME + codeLength > Dsp56300::PSIZE || STATE_BASE + command[0] + stateLength > 0x1000) return false;

	if (!s_gp) s_gp = new Dsp56300;
	s_gp->Reset();
	s_gp->scratch.assign(SCRATCH_DELAYS + totalScratch, 0);
	memcpy(s_gp->scratch.data(), copy.data(), size);
	for (DWORD i = 0; i < codeLength; i++) s_gp->p[PROCESS_FRAME + i] = ScratchWord(IMAGE_CODE + i * 4) & 0xFFFFFF;
	s_gp->CodeChanged();
	DWORD stateAt = IMAGE_CODE + codeLength * 4;
	for (DWORD i = 0; i < stateLength; i++) s_gp->WriteX(STATE_BASE + command[0] + i, ScratchWord(stateAt + i * 4));

	s_codeLength = codeLength;
	s_effects.clear();
	s_imageDesc = {};
	s_imageDesc.effectCount = count;
	s_imageDesc.totalScratchSize = totalScratch;
	for (DWORD i = 0; i < count; i++) {
		EffectMap map;
		map.scratchState = maps[i][2];
		map.stateWord = STATE_BASE + (maps[i][2] - stateAt) / 4;
		map.stateBytes = maps[i][3];
		if (maps[i][2] < stateAt || map.stateWord + map.stateBytes / 4 > 0x1000) map.stateBytes = 0;
		s_effects.push_back(map);
		EffectImageMap & out = s_imageDesc.maps[i];
		out.codeSegment = &s_gp->p[std::min<DWORD>(PROCESS_FRAME + (maps[i][0] - IMAGE_CODE) / 4, Dsp56300::PSIZE - 1)];
		out.codeSize = maps[i][1];
		out.stateSegment = &s_gp->x[std::min<DWORD>(map.stateWord, Dsp56300::XSIZE - 1)];
		out.stateSize = maps[i][3];
		out.yMemorySegment = &s_gp->y[std::min<DWORD>(maps[i][4], Dsp56300::YSIZE - 1)];
		out.yMemorySize = maps[i][5];
		out.scratchSegment = &s_gp->scratch[std::min<size_t>(maps[i][6], s_gp->scratch.size() - 1)];
		out.scratchSize = maps[i][7];
	}
	s_lowestScratchOffset = SCRATCH_IMAGE;
	s_stateSizeToCommit = 0;
	s_stateLoad = {};
	s_reverb = {};
	s_gpLoaded = true;
	s_gpFailed = false;
	HostLog("sound: effects image of %u effects on the global processor (%u words of code, %u of state, %u bytes of delay lines)",
		count, codeLength, stateLength, totalScratch);
	return true;
}

// ---------------------------------------------------------------- the I3DL2 reverb's parameters (i3dl2.cpp)

LONG FloatToLong(float x) { return (LONG)x; }

float MillibelsToLinear(LONG x) { return powf(10.0f, (float)std::clamp<LONG>(x, -10000, 0) / 2000.0f); }

LONG DistanceToMillibels(float x) { return x >= 1.0f ? FloatToLong(-2000.0f * (float)log10(x)) : 0; }

constexpr DWORD REVERB_RATE = 24000;
constexpr float SCALE16 = 65536.0f, SCALE23 = 8388608.0f, PI = 3.14159265f;

void ListenerLoPass(LONG gain, LONG gainHF, float hfReference, float samplesPerSec, float * a, float * b) {
	double w = 2.0f * PI * hfReference / samplesPerSec;
	if (gain <= VOLUME_MIN) {
		*a = 0.0f;
		*b = 0.0f;
	} else if (gain == 0 && gainHF == 0) {
		*a = 0.0f;
		*b = 1.0f;
	} else if (gainHF == 0) {
		*a = 0.0f;
		*b = MillibelsToLinear(gain);
	} else {
		double k = MillibelsToLinear(gain), g = MillibelsToLinear(2 * gainHF), cosW = cos(w);
		double fa = (1.0 - g * cosW - sqrt(2.0 * g * (1.0 - cosW) - g * g * (1.0 - cosW * cosW))) / (1.0 - g);
		*a = (float)fa;
		*b = (float)(k * (1.0 - fa));
	}
}

void ReverbDecayFilter(DWORD * coefficients, DWORD delay, float decayTime, float decayHFRatio, float hfReference) {
	float f = (float)delay / (float)REVERB_RATE;
	f = -6000.0f * (f / decayTime);
	LONG gain = FloatToLong(f);
	if (decayHFRatio < 1.0f) f /= decayHFRatio;
	LONG gainHF = FloatToLong(f) - gain;
	float a, b;
	ListenerLoPass(gain, gainHF, hfReference, (float)REVERB_RATE, &a, &b);
	coefficients[0] = FloatToLong(a * SCALE23);
	coefficients[1] = FloatToLong(b * SCALE23);
}

// CI3dl2Listener::Initialize: the processor gives the delay lines' lengths in bytes
void ReverbInitialize(ReverbParams & d) {
	for (auto & line : d.delayLines) {
		line.length--;
		line.length /= 4;
		line.length++;
	}
	d.channelCount = 4;
	for (auto & iir : d.iir) iir.delay = 0;
}

// CI3dl2Listener::CalculateI3dl2: the listener's reverb properties as the delays, gains and filters of the effect
void ReverbCalculate(ReverbParams & d, const I3dl2Listener & p) {
	static const float reflectionData[4][5] = {
		{ 0.57f, -0.40f, 0.1052f, 0.003651f, 0.2469f },
		{ 0.52f, 0.40f, 0.0673f, 0.003515f, 0.2209f },
		{ 0.54f, -0.40f, 0.1737f, 0.003673f, 0.2311f },
		{ 0.60f, -0.40f, 0.2404f, 0.003946f, 0.2608f } };
	static const float shortReverbInputFactor[4][2] = { { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f }, { -1.0f, -1.0f } };
	static const float longReverbInputDelay[2][4] = {
		{ 0.040023f, 0.288186f, 0.603764f, 0.851905f },
		{ 0.021224f, 0.375420f, 0.623583f, 0.759229f } };
	float diffusion = p.diffusion / 100.0f, density = p.density / 100.0f;
	float size = (p.decayTime - 1.0f) * 5.0f;
	size *= 2.0f - density;
	if (size < 1.0f) size = 1.0f;
	if (size > 60.0f) size = 60.0f;

	ReverbInitialize(d);
	{  // the input filter
		float a, b;
		ListenerLoPass(0, p.roomHF, p.hfReference, (float)std::max<DWORD>(REVERB_RATE, RATE), &a, &b);
		d.iir[0].coefficients[0] = FloatToLong(a * SCALE23);
		d.iir[0].coefficients[1] = FloatToLong(b * SCALE23);
	}
	float reflectionsGain = MillibelsToLinear(p.room + p.reflections);
	for (int i = 0; i < 4; i++) d.reflectionsOutputGain[i] = FloatToLong(reflectionData[i][0] * reflectionsGain * SCALE16);
	d.reflectionsInputDelay[0] = FloatToLong(p.reflectionsDelay * REVERB_RATE);
	float reverbGain = MillibelsToLinear(p.room + p.reverb);
	d.shortReverbOutputGain = FloatToLong(reverbGain * SCALE16);
	d.longReverbOutputGain = FloatToLong(reverbGain * SCALE16);
	d.shortReverbInputDelay = FloatToLong(p.reverbDelay * REVERB_RATE);
	for (int i = 0; i < 4; i++) d.reflectionsInputDelay[1 + i] = FloatToLong(reflectionData[i][2] * (float)d.shortReverbInputDelay);
	for (int i = 0; i < 4; i++)
		d.reflectionsFeedbackDelay[i] = FloatToLong((reflectionData[i][3] + reflectionData[i][4] * p.reverbDelay) * REVERB_RATE);
	{  // the size
		float sizeFactor = size < 2.5f ? (size - 0.8f) / (2.5f - 0.8f) : 1.0f;
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 2; j++) d.longReverbInputDelay[2 * i + j] = FloatToLong(longReverbInputDelay[j][i] * sizeFactor * REVERB_RATE);
		d.longReverbFeedbackDelay = FloatToLong(sizeFactor * REVERB_RATE);
	}
	{  // the decay times
		DWORD reverb[2], feedback[2];
		ReverbDecayFilter(reverb, d.longReverbFeedbackDelay / 4, p.decayTime, p.decayHFRatio, p.hfReference);
		for (int i = 0; i < 3; i++) {
			d.iir[1 + i].coefficients[0] = reverb[0];
			d.iir[1 + i].coefficients[1] = reverb[1];
		}
		ReverbDecayFilter(feedback, d.longReverbFeedbackDelay, p.decayTime, p.decayHFRatio, p.hfReference);
		for (int i = 0; i < 2; i++) {
			d.iir[8 + i].coefficients[0] = feedback[0];
			d.iir[8 + i].coefficients[1] = feedback[1];
		}
		for (int i = 0; i < 4; i++)
			ReverbDecayFilter(d.iir[4 + i].coefficients, d.delayLines[8 + i].length, p.decayTime, p.decayHFRatio, p.hfReference);
	}
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 2; j++) d.shortReverbInputGain[i * 2 + j] = FloatToLong(shortReverbInputFactor[i][j] * diffusion * SCALE23);
	d.longReverbCrossfeedGain = FloatToLong(SCALE23 * diffusion / (2 + 4 - 1));
	d.longReverbInputGain = FloatToLong(SCALE23 * (1.0f - diffusion));

	for (auto & line : d.delayLines) line.length = (line.length + 1) & ~3;
	for (DWORD & v : d.reflectionsInputDelay) v = (v + 1) & ~3;
	for (DWORD & v : d.longReverbInputDelay) v = (v + 1) & ~3;
	d.shortReverbInputDelay = (d.shortReverbInputDelay + 1) & ~3;
	for (DWORD & v : d.reflectionsFeedbackDelay) v = (v + 1) & ~3;
	d.longReverbFeedbackDelay = (d.longReverbFeedbackDelay + 1) & ~3;
	for (auto & line : d.delayLines) line.length--;
	for (int i = 1; i < 5; i++) d.reflectionsInputDelay[i] += d.reflectionsInputDelay[0];
	d.shortReverbInputDelay += d.reflectionsInputDelay[0];

	// the long reverb's taps, two to each of the main delay line's four buffers, squeezed into a buffer too short
	DWORD endOfLast = 0;
	for (int i = 0; i < 4; i++) {
		DWORD endOfThis = d.longReverbInputDelay[2 * i + 1];
		DWORD longest = std::max(d.longReverbInputDelay[2 * i], d.longReverbInputDelay[2 * i + 1]);
		if (longest - endOfLast > d.delayLines[i].length) {
			float timeScale = (float)d.delayLines[i].length / (float)(longest - endOfLast);
			d.longReverbInputDelay[2 * i] = FloatToLong((float)(d.longReverbInputDelay[2 * i] - endOfLast) * timeScale);
			d.longReverbInputDelay[2 * i + 1] = FloatToLong((float)(d.longReverbInputDelay[2 * i + 1] - endOfLast) * timeScale);
			for (int j = 0; j < 2; j++) d.longReverbInputDelay[2 * i + j] = (d.longReverbInputDelay[2 * i + j] + 1) & ~3;
		} else {
			d.longReverbInputDelay[2 * i] -= endOfLast;
			d.longReverbInputDelay[2 * i + 1] -= endOfLast;
		}
		endOfLast = endOfThis;
	}
	for (int i = 0; i < 4; i++)
		if (d.reflectionsFeedbackDelay[i] > d.delayLines[4 + i].length) d.reflectionsFeedbackDelay[i] = d.delayLines[4 + i].length;
	if (d.longReverbFeedbackDelay > d.delayLines[12].length) d.longReverbFeedbackDelay = d.delayLines[12].length;
	for (DWORD & v : d.shortReverbInputGain) {
		if ((LONG)v > 8388607) v = 8388607;
		else if ((LONG)v < -8388607) v = (DWORD)-8388607;
	}
	for (DWORD & v : d.reflectionsInputDelay) v *= 4;
	d.shortReverbInputDelay *= 4;
	for (DWORD & v : d.longReverbInputDelay) v *= 4;
	for (DWORD & v : d.reflectionsFeedbackDelay) v *= 4;
	d.longReverbFeedbackDelay *= 4;
}

// CMcpxAPU::Commit3dSettings: the listener's orientation, and its reverb to the effect in the image. Returns the
// mask it covered.
DWORD CommitListener() {
	DWORD mask = s_listenerMask;
	if (mask & 0x26) {
		const Vector3 & f = s_listener.orientFront, & t = s_listener.orientTop;
		s_listenerRight = { f.z * t.y - f.y * t.z, f.x * t.z - f.z * t.x, f.y * t.x - f.x * t.y };
	}
	if ((mask & CALC_I3DL2LISTENER) && s_reverbIndex != NOT_USED) {
		if (GetEffectData(s_reverbIndex, 0, &s_reverb, 0x118)) {
			ReverbInitialize(s_reverb);
			ReverbCalculate(s_reverb, s_listenerI3dl2);
			s_reverb.flags |= 4;
			SetEffectData(s_reverbIndex, 0x10, &s_reverb.flags, 4, true);
			SetEffectData(s_reverbIndex, 0x118, (const BYTE *)&s_reverb + 0x118, 0x220 - 0x118, true);
			CommitEffectChanges();
			HostEvent("sound: reverb room %d, decay %.2f s, reflections %d, reverb %d", s_listenerI3dl2.room, s_listenerI3dl2.decayTime,
					s_listenerI3dl2.reflections, s_listenerI3dl2.reverb);
		}
	}
	return mask;
}

// ---------------------------------------------------------------- a 3D buffer's calculations (hrtf.cpp, i3dl2.cpp)

LONG RatioToPitch(float ratio) { return lrintf(4096.0f * log2f(ratio)); }

LONG CalculatePitch(DWORD frequency) { return frequency == RATE ? 0 : RatioToPitch((float)frequency * (1.0f / RATE)); }

float Magnitude(const Vector3 & v) { return (float)sqrt((double)(v.x * v.x + v.y * v.y + v.z * v.z)); }

HrtfPair GetHrtfFilterPair(float azimuth, float elevation) {
	int nElevation = FloatToLong(elevation >= 0.0f ? elevation + 3.0f : elevation - 3.0f) / 6 * 6;
	int absElevation = abs(nElevation);
	float absAzimuth = fabsf(azimuth);
	int nAzimuth;
	if (absElevation == 90) nAzimuth = 0;
	else if (absElevation > 60) nAzimuth = FloatToLong(absAzimuth + 6.0f) / 12 * 12;
	else if (absElevation > 30) nAzimuth = FloatToLong(absAzimuth + 3.0f) / 6 * 6;
	else nAzimuth = FloatToLong(absAzimuth + 1.5f) / 3 * 3;
	nAzimuth /= 3;
	nElevation = (nElevation + 90) / 6;
	if (nAzimuth < 0 || nAzimuth >= 61) nAzimuth = 0;
	if (nElevation < 0 || nElevation >= 31) nElevation = 0;
	WORD index = s_hrtfFilterIndex[nAzimuth][nElevation];
	HrtfPair pair;
	if (azimuth >= 0) {
		pair.left = &s_hrtfFilters[index];
		pair.right = &s_hrtfFilters[index + 1];
	} else {
		pair.right = &s_hrtfFilters[index];
		pair.left = &s_hrtfFilters[index + 1];
	}
	return pair;
}

// CHrtfSource::Calculate3d over the functions of CFullHrtfSource
void Calculate3d(Buffer & b, DWORD mask) {
	const Buffer3DParameters & s = b.params3D;
	if (mask & CALC_NORMPOS) {
		if (s.mode == 0) {
			b.normPos = { s.position.x - s_listener.position.x, s.position.y - s_listener.position.y, s.position.z - s_listener.position.z };
		} else {
			b.normPos = s.position;
		}
		Vector3 & n = b.normPos;
		if (!n.x && !n.y && !n.z) {
			b.magPos = 0.0f;
		} else if (n.x == FLT_MAX || n.y == FLT_MAX || n.z == FLT_MAX) {
			b.magPos = FLT_MAX;
		} else {
			float magnitude = Magnitude(n);
			n = { n.x / magnitude, n.y / magnitude, n.z / magnitude };
			b.magPos = magnitude;
		}
	}
	if (mask & CALC_LEFTRIGHT) {
		const Vector3 & n = b.normPos, & f = s_listener.orientFront, & t = s_listener.orientTop, & r = s_listenerRight;
		float dotFront = f.x * n.x + f.z * n.z + f.y * n.y;
		float dotRight = r.x * n.x + r.z * n.z + r.y * n.y;
		if (b.magPos != 0.0) {
			float dotTop = t.x * n.x + t.z * n.z + t.y * n.y;
			float absTop = fabsf(dotTop);
			float magnitude = (float)sqrt((double)(dotRight * dotRight + dotFront * dotFront));
			if (absTop < magnitude) b.elevation = absTop / magnitude * 45.0f;
			else b.elevation = 90.0f - (magnitude / absTop * 45.0f);
			if (dotTop < 0.0f) b.elevation = -b.elevation;
			float absFront = fabsf(dotFront), absRight = fabsf(dotRight);
			if (absFront > absRight) b.azimuth = absRight / absFront * 45.0f;
			else if (absRight == 0.0f) b.azimuth = 0.0f;
			else b.azimuth = 90.0f - (absFront / absRight * 45.0f);
		} else {
			b.elevation = 0.0f;
			b.azimuth = 0.0f;
		}
		if (!(b.elevation == b.elevation)) b.elevation = 0.0f;  // a degenerate orientation
		if (dotFront < 0.0f) b.azimuth = 180.0f - b.azimuth;
		if (dotRight < 0.0f) b.azimuth = -b.azimuth;
		b.filterPair = GetHrtfFilterPair(b.azimuth, b.elevation);
	}
	if (mask & CALC_DISTANCE) {
		float rolloff = s_listener.rolloffFactor * s.rolloffFactor;
		if (s.minDistance >= b.magPos || !(rolloff > 0.0f)) b.distanceVolume = 0;
		else if (s.maxDistance <= b.magPos) b.distanceVolume = DistanceToMillibels((s.maxDistance / s.minDistance - 1.0f) * rolloff + 1.0f);
		else b.distanceVolume = DistanceToMillibels((float)b.magPos / s.minDistance * rolloff);
	}
	if (mask & CALC_DIRECTION) {
		const Vector3 & c = s.coneOrientation, & n = b.normPos;
		float absMinus = Magnitude({ c.x - n.x, c.y - n.y, c.z - n.z });
		float absPlus = Magnitude({ c.x + n.x, c.y + n.y, c.z + n.z });
		if (absPlus < absMinus) b.thetaS = 4.0f * (absPlus / absMinus * 45.0f);
		else b.thetaS = 4.0f * (90.0f - (absMinus / absPlus * 45.0f));
	}
	if (mask & CALC_CONE) {
		if (b.thetaS <= (float)s.insideConeAngle) b.coneVolume = 0;
		else if (s.insideConeAngle < s.outsideConeAngle && b.thetaS >= (float)s.outsideConeAngle) b.coneVolume = s.coneOutsideVolume;
		else b.coneVolume = FloatToLong((b.thetaS - (float)s.insideConeAngle) * s.coneOutsideVolume /
			(float)std::max<DWORD>(1, s.outsideConeAngle - s.insideConeAngle));
	}
	if (mask & CALC_FRONTREAR) {
		// no surround speakers: all of it to the front bins
		b.frontVolume = 0;
		b.rearVolume = VOLUME_MIN;
	}
	if (mask & CALC_DOPPLER) {
		const Vector3 & n = b.normPos;
		float velocity = (s.velocity.z - s_listener.velocity.z) * n.z + (s.velocity.y - s_listener.velocity.y) * n.y +
			(s.velocity.x - s_listener.velocity.x) * n.x;
		velocity *= s.dopplerFactor;
		velocity *= s_listener.dopplerFactor;
		velocity *= s.distanceFactor;
		velocity *= s_listener.distanceFactor;
		if (!velocity) b.dopplerPitch = 0;
		else if (velocity >= 342.0f) b.dopplerPitch = PITCH_MIN;
		else if (velocity <= -342.0f) b.dopplerPitch = 4096;
		else b.dopplerPitch = RatioToPitch(1.0f - velocity / 342.0f);
	}
}

int SourceLoPass(LONG gain, LONG gainHF, float hfReference, float samplesPerSec) {
	if (gain <= VOLUME_MIN || gainHF == 0) return 0;
	double w = 2.0f * PI * hfReference / samplesPerSec;
	double cosW = cos(w), g = MillibelsToLinear(2 * gainHF);
	float a = (float)((1.0 - g * cosW - sqrt(2.0 * g * (1.0 - cosW) - g * g * (1.0 - cosW * cosW))) / (1.0 - g));
	return a >= 1.0f ? 65535 : FloatToLong(a * 65536.0f);
}

// CI3dl2Source::CalculateI3dl2 (its source HF level from the room level, as the original has it)
void CalculateI3dl2Source(Buffer & b, float distance) {
	const I3dl2Buffer & p = b.i3dl2;
	distance *= s_listenerI3dl2.roomRolloffFactor;
	distance *= p.roomRolloffFactor;
	float obstruction = (float)p.obstructionHF * p.obstructionLFRatio, occlusion = (float)p.occlusionHF * p.occlusionLFRatio;
	b.sourceDirect = p.direct + FloatToLong(obstruction + occlusion);
	float obstructionHF = (float)p.obstructionHF * (1.0f - p.obstructionLFRatio), occlusionHF = (float)p.occlusionHF * (1.0f - p.occlusionLFRatio);
	b.sourceDirectHF = std::clamp<LONG>(p.directHF + FloatToLong(obstructionHF + occlusionHF), -10000, 0);
	float reverbFeed = occlusion;
	if (distance > 1.0f) reverbFeed += DistanceToMillibels(distance);
	b.sourceRoom = p.room + FloatToLong(reverbFeed);
	b.sourceRoomHF = std::clamp<LONG>(p.room + FloatToLong(occlusionHF), -10000, 0);
	b.directIir = SourceLoPass(0, b.sourceDirectHF, s_listenerI3dl2.hfReference, (float)RATE);
	b.reverbIir = SourceLoPass(0, b.sourceRoomHF, s_listenerI3dl2.hfReference, (float)RATE);
}

// ---------------------------------------------------------------- the voice's registers (mcpvoice.cpp)

bool Is3D(const Buffer & b) { return (b.flags & CTRL3D) != 0; }

// CMcpxVoiceClient::ConvertVolumeValues: the attenuation of each of the voice's eight bins, in 64ths of a decibel
void ConvertVolumes(Buffer & b) {
	bool volume3D = false;
	LONG l3dVolume = 0, frontDirect = 0, rearDirect = 0, reverbSend = 0;
	if (Is3D(b) && b.params3D.mode != MODE_DISABLE) {
		l3dVolume = b.distanceVolume + b.coneVolume;
		frontDirect = std::min<LONG>(l3dVolume + b.frontVolume + b.sourceDirect, 0);
		rearDirect = std::min<LONG>(l3dVolume + b.rearVolume + b.sourceDirect, 0);
		reverbSend = std::min<LONG>(l3dVolume + b.sourceRoom, 0);
		volume3D = true;
	}
	for (DWORD i = 0; i < 8; i++) {
		if (i >= b.mixBinCount) {
			b.volumeRegisters[i] = 0xFFF;
			continue;
		}
		BYTE bin = b.mixBins[i];
		LONG volume = -b.volume;
		volume -= b.mixBinVolumes[bin];
		if (volume3D) {
			switch (bin) {
			case 6: case 7: volume -= frontDirect; break;
			case 8: case 9: volume -= rearDirect; break;
			case BIN_I3DL2: volume -= reverbSend; break;
			default: volume -= l3dVolume; break;
			}
		}
		// the original shifts and divides as unsigned: a volume above full comes out as the limit
		DWORD value = ((DWORD)volume << 6) / 100;
		b.volumeRegisters[i] = (WORD)std::min<DWORD>(value, 0xFFF);
	}
}

void ConvertPitch(Buffer & b) {
	LONG pitch = b.pitch;
	if (Is3D(b) && b.params3D.mode != MODE_DISABLE) pitch += b.dopplerPitch;
	b.pitchRegister = std::clamp<LONG>(pitch, PITCH_MIN, PITCH_MAX);
}

// A coefficient in 128ths, under the three bits of headroom the voice's filters have (CFG_FMT_HEADROOM_SRC1_FLT3):
// the largest gain of any of the 2222 filters is 5.8, which those three bits hold without limiting.
float Coefficient(BYTE c) { return ((c & 0x80) ? -(float)(c & 0x7F) : (float)c) * (1.0f / 1024.0f); }

// How loud a filter leaves the body of a sound: its gain over 250 Hz to 2 kHz.
float FilterLevel(const HrtfFilter & f) {
	static const float bands[] = { 250.0f, 500.0f, 1000.0f, 2000.0f };
	float power = 0.0f;
	for (float hz : bands) {
		float w = 2.0f * (float)PI * hz / RATE, re = 0.0f, im = 0.0f;
		for (int i = 0; i < 31; i++) {
			float c = Coefficient(f.coefficients[i]);
			re += c * cosf(w * i);
			im -= c * sinf(w * i);
		}
		power += re * re + im * im;
	}
	return sqrtf(power / (float)std::size(bands));
}

// CMcpxVoiceClient::LoadHrtfFilter: the pair to the voice's other filter, which the mixer fades over to. The ear
// away from the source hears it later, by its filter's delay. With the HRTF off (as it is unless jsrf.ini has hrtf=1 or the mode is Classic) each ear has its
// filter's level and delay and none of its colour: the sound is as loud and from the same side, and not muffled.
void LoadHrtfFilter(Buffer & b, bool snap) {
	HrtfPair pair = b.filterPair;
	if (b.params3D.mode == MODE_DISABLE || !pair.left) pair = { &s_hrtfDisabled, &s_hrtfDisabled };
	LONG itd = b.azimuth >= 0.0f ? (LONG)pair.left->delay : -(LONG)pair.right->delay;
	HrtfEar next[2];
	for (int i = 0; i < 31; i++) {
		next[0].taps[i] = Coefficient(pair.left->coefficients[i]);
		next[1].taps[i] = Coefficient(pair.right->coefficients[i]);
	}
	next[0].delay = itd > 0 ? itd : 0;
	next[1].delay = itd < 0 ? -itd : 0;
	b.hrtfFlat = !g_options.hrtf;
	if (b.hrtfFlat) {
		const HrtfFilter * filters[2] = { pair.left, pair.right };
		for (int ear = 0; ear < 2; ear++) {
			memset(next[ear].taps, 0, sizeof next[ear].taps);
			next[ear].taps[0] = FilterLevel(*filters[ear]);
		}
	}
	if (snap || !b.hrtfLoaded) {
		b.hrtfFade = 0;
	} else {
		if (!memcmp(next, b.ears, sizeof next)) return;
		memcpy(b.previousEars, b.ears, sizeof b.ears);
		b.hrtfFade = HRTF_FADE;
	}
	memcpy(b.ears, next, sizeof next);
	b.hrtfLoaded = true;
}

// CMcpxVoiceClient::Commit3dSettings: recalculates what the buffer's and the listener's changes cover and gives it
// to the voice. A voice that is not playing keeps its mask until it plays.
void Commit3d(Buffer & b, bool starting) {
	if (!Is3D(b)) return;
	bool disabled = b.params3D.mode == MODE_DISABLE;
	bool reload = starting;
	if (b.mode3D != b.params3D.mode) {
		if (disabled != (b.mode3D == MODE_DISABLE)) reload = true;
		b.mode3D = b.params3D.mode;
		b.parameterMask |= 0xFF;
	}
	DWORD mask = b.parameterMask;
	if (!disabled) {
		HrtfPair previous = b.filterPair;
		Calculate3d(b, mask);
		if (previous.left != b.filterPair.left || previous.right != b.filterPair.right) reload = true;
		if (mask & CALC_I3DL2SOURCE) CalculateI3dl2Source(b, (float)b.magPos);
	}
	b.parameterMask &= ~mask;
	ConvertVolumes(b);
	ConvertPitch(b);
	if (reload) LoadHrtfFilter(b, starting);
}

// A change to a 3D buffer: now, or with the next CommitDeferredSettings.
void Changed3d(Buffer & b, DWORD mask, DWORD apply) {
	if (!Is3D(b)) return;
	b.parameterMask |= mask;
	if (!(apply & 1)) {
		b.parameterMask |= s_listenerMask;
		if (b.playing) Commit3d(b, false);
	}
}

// CDirectSound::CommitDeferredSettings
void CommitAll() {
	DWORD mask = CommitListener();
	for (Buffer * b : s_buffers) {
		if (!Is3D(*b)) continue;
		b->parameterMask |= s_listenerMask;
		if (b->playing) Commit3d(*b, false);
	}
	s_listenerMask &= ~mask;
}

void ChangedListener(DWORD mask, DWORD apply) {
	s_listenerMask |= mask;
	if (!(apply & 1)) CommitAll();
}

// CDirectSoundVoiceSettings::SetMixBins
void SetMixBins(Buffer & b, const MixBins * bins) {
	static const MixBinVolumePair stereo[] = { { 0, 0 }, { 1, 0 } };
	static const MixBinVolumePair four[] = { { 0, 0 }, { 1, 0 }, { 4, 0 }, { 5, 0 } };
	static const MixBinVolumePair six[] = { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 } };
	static const MixBinVolumePair spatial[] = { { 6, 0 }, { 8, 0 }, { 7, 0 }, { 9, 0 }, { BIN_I3DL2, 0 } };
	const MixBinVolumePair * pairs;
	DWORD count;
	if (bins && bins->count && bins->count <= 8 && bins->pairs) {
		pairs = bins->pairs;
		count = bins->count;
	} else if (Is3D(b)) {
		pairs = spatial;
		count = 5;
	} else if (b.channels >= 6) {
		pairs = six;
		count = 6;
	} else if (b.channels >= 4) {
		pairs = four;
		count = 4;
	} else {
		pairs = stereo;  // a mono buffer plays in both
		count = 2;
	}
	b.mixBinCount = 0;
	for (DWORD i = 0; i < count; i++) {
		BYTE bin = (BYTE)(pairs[i].bin & 31);
		b.mixBins[b.mixBinCount++] = bin;
		b.mixBinVolumes[bin] = pairs[i].volume;
	}
}

// ---------------------------------------------------------------- the voice processor

DWORD Frames(const Buffer & b, DWORD bytes) {
	if (b.tag == XBOX_ADPCM) return bytes / (36 * b.channels) * 64;
	return bytes / (b.channels * b.bits / 8);
}

DWORD ByteAt(const Buffer & b, long long frame) {
	if (b.tag == XBOX_ADPCM) return (DWORD)(frame / 64) * 36 * b.channels;
	return (DWORD)frame * (b.channels * b.bits / 8);
}

// Xbox ADPCM: blocks of 36 bytes a channel, a first sample and a step index, then 4 bytes of each channel in turn.
// A block is 64 samples: the first as it stands, then 63 of the 64 codes.
void DecodeBlock(Buffer & b, long long block) {
	static const int steps[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
		73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
		724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
		4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
		24623, 27086, 29794, 32767 };
	static const int moves[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
	const BYTE * source = b.data + (size_t)block * 36 * b.channels;
	int channels = b.channels > 2 ? 2 : b.channels;
	for (int c = 0; c < channels; c++) {
		const BYTE * header = source + 4 * c;
		int predictor = (SHORT)(header[0] | header[1] << 8);
		int index = std::min<int>(header[2], 88);
		b.decoded[0][c] = (SHORT)predictor;
		for (int i = 0; i < 63; i++) {
			const BYTE * word = source + 4 * b.channels + (i / 8) * 4 * b.channels + 4 * c;
			int nibble = (word[(i % 8) / 2] >> ((i & 1) * 4)) & 15;
			int step = steps[index];
			int delta = step >> 3;
			if (nibble & 4) delta += step;
			if (nibble & 2) delta += step >> 1;
			if (nibble & 1) delta += step >> 2;
			predictor = std::clamp(predictor + ((nibble & 8) ? -delta : delta), -32768, 32767);
			index = std::clamp(index + moves[nibble], 0, 88);
			b.decoded[i + 1][c] = (SHORT)predictor;
		}
	}
	if (channels == 1)
		for (int i = 0; i < 64; i++) b.decoded[i][1] = b.decoded[i][0];
	b.block = block;
}

void Sample(Buffer & b, long long frame, float & left, float & right) {
	if (b.tag == XBOX_ADPCM) {
		long long block = frame / 64;
		if (block != b.block) DecodeBlock(b, block);
		left = b.decoded[frame % 64][0] * (1.0f / 32768.0f);
		right = b.decoded[frame % 64][1] * (1.0f / 32768.0f);
	} else if (b.bits == 16) {
		const SHORT * s = (const SHORT *)b.data + (size_t)frame * b.channels;
		left = s[0] * (1.0f / 32768.0f);
		right = b.channels > 1 ? s[1] * (1.0f / 32768.0f) : left;
	} else {
		const BYTE * s = b.data + (size_t)frame * b.channels;
		left = (s[0] - 128) * (1.0f / 128.0f);
		right = b.channels > 1 ? (s[1] - 128) * (1.0f / 128.0f) : left;
	}
}

// The resampler: a Kaiser-windowed sinc, 64 taps (more for a voice played faster than the output's rate), the position
// between two frames to a 512th of a frame with the weights interpolated between the two nearest phases. Its passband
// ends below the lower of the two rates' Nyquists, with the stopband reached just under it: a sound effect, mostly
// 22.05 kHz here, then leaves no mirror image of its top octave above 11 kHz, and a voice pitched past the output's rate
// leaves none folded back. (A sinc of eight taps cut at the source's Nyquist, as here before, put the 7-10 kHz of every
// effect back in at 12-15 kHz only 7 to 30 dB down: a metallic fizz.)
constexpr int KERNEL_TAPS = 64;
constexpr double KERNEL_BETA = 8.0, KERNEL_CUTOFF = 0.91;

struct Kernel {
	int taps = 0, half = 0;     // the taps run from half - 1 frames before the cursor's to half after
	std::vector<float> table;   // (SINC_PHASES + 1) phases of taps weights
};

double Bessel0(double x) {
	double sum = 1.0, term = 1.0;
	for (int k = 1; k < 40; k++) {
		term *= (x / (2.0 * k)) * (x / (2.0 * k));
		sum += term;
	}
	return sum;
}

// The kernel for a voice taking `step` frames of its own a frame of the output. Every step at or below one shares the
// first kernel; above, steps are rounded up to a 32nd and each kept as it is first needed (only the mixer's thread
// asks). The pitch register tops out at a step of four times a 48 kHz source's, where a kernel's 256 taps still fit
// the history.
const Kernel & KernelFor(double step) {
	static std::vector<Kernel> kernels(1 + 32 * 3);
	static_assert(KERNEL_TAPS * 4 <= HISTORY / 2);
	int index = step <= 1.0 ? 0 : std::min<int>((int)kernels.size() - 1, (int)ceil((step - 1.0) * 32.0));
	Kernel & k = kernels[index];
	if (k.taps) return k;
	double stretch = 1.0 + index / 32.0;
	k.half = (int)ceil(KERNEL_TAPS / 2 * stretch);
	k.taps = 2 * k.half;
	k.table.resize((size_t)(SINC_PHASES + 1) * k.taps);
	double cutoff = KERNEL_CUTOFF / stretch, norm = Bessel0(KERNEL_BETA);
	for (int phase = 0; phase <= SINC_PHASES; phase++) {
		float * w = &k.table[(size_t)phase * k.taps];
		double sum = 0.0;
		for (int tap = 0; tap < k.taps; tap++) {
			double x = (tap - (k.half - 1)) - (double)phase / SINC_PHASES, ratio = x / k.half;
			double window = fabs(ratio) < 1.0 ? Bessel0(KERNEL_BETA * sqrt(1.0 - ratio * ratio)) / norm : 0.0;
			double y = 3.14159265358979323846 * x * cutoff;
			double sinc = fabs(y) < 1e-9 ? 1.0 : sin(y) / y;
			w[tap] = (float)(sinc * window);
			sum += w[tap];
		}
		for (int tap = 0; tap < k.taps; tap++) w[tap] = (float)(w[tap] / sum);   // a gain of exactly one at every phase
	}
	return k;
}

void BuildSinc() { KernelFor(1.0); }

struct Region {
	long long total, loopStart, loopEnd;
	bool looping;
};

Region RegionOf(const Buffer & b) {
	Region r;
	r.total = Frames(b, b.bytes);
	r.loopStart = 0;
	r.loopEnd = r.total;
	r.looping = b.looping;
	if (b.looping && b.loopLength) {
		r.loopStart = std::min<long long>(Frames(b, b.loopStart), r.total);
		r.loopEnd = std::min<long long>(r.total, r.loopStart + Frames(b, b.loopLength));
	}
	if (r.loopEnd <= r.loopStart) r.looping = false;
	return r;
}

// The next frame of the buffer into the resampler's history.
void Take(Buffer & b, const Region & r) {
	float left = 0.0f, right = 0.0f;
	if (r.looping && b.ahead >= r.loopEnd) b.ahead = r.loopStart + (b.ahead - r.loopEnd) % (r.loopEnd - r.loopStart);
	if (b.ahead >= 0 && b.ahead < r.total) Sample(b, b.ahead, left, right);
	b.ahead++;
	b.history[0][b.taken & (HISTORY - 1)] = left;
	b.history[1][b.taken & (HISTORY - 1)] = right;
	b.taken++;
}

// The history from the play cursor: the frames before it are silence at a start.
void Prime(Buffer & b, const Region & r) {
	memset(b.history, 0, sizeof b.history);
	b.ahead = b.cursor;
	b.taken = b.at = 0;
	b.primed = true;
}

float Attenuation(WORD value) { return value >= 0xFFF ? 0.0f : powf(10.0f, value / (64.0f * -20.0f)); }

// A frame of one voice into the bins.
void MixVoice(Buffer & b, float bins[BINS][FRAME]) {
	Region region = RegionOf(b);
	if (!region.total) return;
	if (!b.primed) Prime(b, region);
	b.block = -1;  // the data may have been written since
	double step = pow(2.0, b.pitchRegister / 4096.0);
	const Kernel & kernel = KernelFor(step);
	bool mono = b.channels == 1;
	float source[2][FRAME];
	int count = 0;
	for (; count < FRAME; count++) {
		long long end = region.looping ? region.loopEnd : region.total;
		if (b.cursor >= end) {
			if (!region.looping) {
				b.playing = false;
				b.cursor = 0;
				b.fraction = 0;
				b.primed = false;
				break;
			}
			b.cursor = region.loopStart + (b.cursor - end) % (end - region.loopStart);
		}
		while (b.taken <= b.at + kernel.half) Take(b, region);
		double scaled = b.fraction * SINC_PHASES;
		int phase = std::min((int)scaled, SINC_PHASES - 1);
		float between = (float)(scaled - phase);
		const float * now = &kernel.table[(size_t)phase * kernel.taps], * next = now + kernel.taps;
		long long first = b.at - (kernel.half - 1);
		float left = 0.0f, right = 0.0f;
		if (mono) {
			for (int tap = 0; tap < kernel.taps; tap++)
				left += b.history[0][(first + tap) & (HISTORY - 1)] * (now[tap] + (next[tap] - now[tap]) * between);
			right = left;
		} else {
			for (int tap = 0; tap < kernel.taps; tap++) {
				float w = now[tap] + (next[tap] - now[tap]) * between;
				DWORD i = (DWORD)((first + tap) & (HISTORY - 1));
				left += b.history[0][i] * w;
				right += b.history[1][i] * w;
			}
		}
		source[0][count] = left;
		source[1][count] = right;
		b.fraction += step;
		while (b.fraction >= 1.0) {
			b.fraction -= 1.0;
			b.cursor++;
			b.at++;
		}
	}
	for (int i = count; i < FRAME; i++) source[0][i] = source[1][i] = 0.0f;

	// a 3D voice: the low pass of its occlusion, then the pair of filters of its direction, an ear to each side's bins
	bool spatial = Is3D(b);
	float ears[2][FRAME], reverb[FRAME];
	if (spatial) {
		if (b.hrtfLoaded && b.hrtfFlat == g_options.hrtf) LoadHrtfFilter(b, false);  // the setting changed: fade over
		float directA = b.directIir * (1.0f / 65536.0f), reverbA = b.reverbIir * (1.0f / 65536.0f);
		for (int i = 0; i < FRAME; i++) {
			float in = source[0][i];
			b.directState = in + (b.directState - in) * directA;
			b.reverbState = in + (b.reverbState - in) * reverbA;
			reverb[i] = b.reverbState;
			b.hrtfHistory[b.hrtfWrite] = b.directState;
			for (int ear = 0; ear < 2; ear++) {
				const HrtfEar & now = b.ears[ear];
				float sum = 0.0f;
				DWORD at = b.hrtfWrite - (DWORD)now.delay;
				for (int tap = 0; tap < 31; tap++) sum += b.hrtfHistory[(at - tap) & 127] * now.taps[tap];
				if (b.hrtfFade > 0) {
					const HrtfEar & before = b.previousEars[ear];
					float old = 0.0f;
					at = b.hrtfWrite - (DWORD)before.delay;
					for (int tap = 0; tap < 31; tap++) old += b.hrtfHistory[(at - tap) & 127] * before.taps[tap];
					sum = old + (sum - old) * (1.0f - (float)b.hrtfFade / HRTF_FADE);
				}
				ears[ear][i] = sum;
			}
			if (b.hrtfFade > 0) b.hrtfFade--;
			b.hrtfWrite = (b.hrtfWrite + 1) & 127;
		}
	}
	static const BYTE spatialBins[4] = { 6, 8, 7, 9 };  // the HRTF's bins, whatever the voice names
	for (DWORD slot = 0; slot < 8; slot++) {
		float target = 0.0f;
		BYTE bin = 0;
		const float * from = source[(slot % b.channels) & 1];
		if (slot < b.mixBinCount) {
			bin = b.mixBins[slot];
			int headroom = bin == BIN_SUBMIX ? 0 : 1;
			if (spatial && slot < 4) {
				bin = spatialBins[slot];
				from = ears[slot >> 1];
			} else if (spatial) {
				from = bin == BIN_I3DL2 ? reverb : source[0];
			}
			target = Attenuation(b.volumeRegisters[slot]) / (float)(1 << headroom);
		}
		float gain = b.gainsSet ? b.gains[slot] : target;
		b.gains[slot] = target;
		if (gain == 0.0f && target == 0.0f) continue;
		float delta = (target - gain) * (1.0f / FRAME);
		float * to = bins[bin];
		for (int i = 0; i < FRAME; i++) {
			gain += delta;
			to[i] += from[i] * gain;
		}
	}
	b.gainsSet = true;
}

// ---------------------------------------------------------------- the frame: voices, global processor, downmix

struct Stats {
	float peak = 0, peakBins[BINS] = {};
	int voices = 0, voices3D = 0, frames = 0, limited = 0;
	uint64_t instructions = 0;
	double seconds = 0;
} s_stats;
bool s_statsOn;

inline int32_t To24(float v) {
	float scaled = v * 8388608.0f;
	if (scaled >= 8388607.0f) return 0x7FFFFF;
	if (scaled <= -8388608.0f) return -0x800000;
	return (int32_t)lrintf(scaled);
}

inline int32_t From24(uint32_t v) { return (int32_t)(v << 8) >> 8; }

// A frame of 32 samples to out, left and right. The voices are mixed with the mixer's lock held, the effects run
// with the processor's.
void Frame(float * out) {
	static float bins[BINS][FRAME];
	memset(bins, 0, sizeof bins);
	while (s_waiting) SwitchToThread();
	// JSRF_MUSICONLY=1, for tests of the music: only the streams of CRI's player are heard (16-bit stereo PCM with the
	// controls of frequency and volume, 0x20 and 0x80: the music and the spoken lines), none of the sound effects, nor a
	// stage's stereo ambience
	static const bool musicOnly = getenv("JSRF_MUSICONLY") && atoi(getenv("JSRF_MUSICONLY"));
	EnterCriticalSection(&s_lock);
	for (Buffer * b : s_buffers) {
		if (!b->playing || !b->data || (b->flags & SUBMIX)) continue;
		if (musicOnly && (b->tag != 1 || b->channels != 2 || (b->flags & 0xA0) != 0xA0)) continue;
		MixVoice(*b, bins);
		if (s_statsOn) (Is3D(*b) ? s_stats.voices3D : s_stats.voices)++;
	}
	LeaveCriticalSection(&s_lock);
	ProcessorLocked processor;
	int32_t speakers[6][FRAME];
	bool ran = false;
	if (s_gpLoaded && !s_gpFailed) {
		ServiceStateLoad();
		uint32_t * x = &s_gp->x[0x1400];
		// The bins go in at half their level and the speakers come out at twice theirs: the processor's 24-bit words
		// saturate at full scale, and music at full volume with loud effects over it reached nine tenths of it. With
		// the room, only the limiter below turns a loud moment down, and nothing is ever cut off. The effects are
		// linear, so the level they run at changes nothing but one bit of their 24 (noise at -138 dB).
		for (int bin = 0; bin < BINS; bin++)
			for (int i = 0; i < FRAME; i++) x[bin * FRAME + i] = (uint32_t)To24(bins[bin][i] * 0.5f) & 0xFFFFFF;
		uint64_t before = s_gp->executed;
		s_gp->interrupts &= ~0x80u;
		if (s_gp->Call(PROCESS_FRAME, FRAME_BUDGET)) {
			for (int bin = 0; bin < 6; bin++)
				for (int i = 0; i < FRAME; i++) speakers[bin][i] = From24(x[bin * FRAME + i]) * 2;
			ran = true;
		} else {
			s_gpFailed = true;
			HostLog("sound: the global processor stopped; the effects image is left out from here on");
		}
		s_stats.instructions += s_gp->executed - before;
	}
	if (!ran) {
		// no image: the default program sends the six speaker bins as they are. After a failure the 3D bins go to
		// the front speakers, so nothing falls silent.
		for (int bin = 0; bin < 6; bin++)
			for (int i = 0; i < FRAME; i++) {
				float v = bins[bin][i];
				if (s_gpFailed && bin == 0) v += (bins[6][i] + bins[8][i]) * 0.5f;
				if (s_gpFailed && bin == 1) v += (bins[7][i] + bins[9][i]) * 0.5f;
				speakers[bin][i] = To24(v * 0.5f) * 2;   // with the same room as through the processor
			}
	}
	// the encode processor's stereo downmix: the centre and a surround at -3 dB to each side, the low frequency
	// channel left out. The console limits the sum to 24 bits, which a loud moment clips; here the sum keeps its
	// size (the speakers may be up to twice full scale, above) and a limiter that looks 64 samples ahead turns it
	// down over the peak instead.
	constexpr int64_t FULL = 0x7FFFFF, HALF_POWER = 0x5A8279;
	constexpr int AHEAD = 64;
	constexpr float CEILING = 0.98f;
	static float delayed[AHEAD][2], wanted[AHEAD], limiterGain = 1.0f;
	static int limiterAt;
	static bool limiterReady;
	if (!limiterReady) {
		for (float & w : wanted) w = 1.0f;
		limiterReady = true;
	}
	for (int i = 0; i < FRAME; i++) {
		int64_t centre = speakers[2][i] * HALF_POWER;
		int64_t left = speakers[0][i] * FULL + centre + speakers[4][i] * HALF_POWER;
		int64_t right = speakers[1][i] * FULL + centre + speakers[5][i] * HALF_POWER;
		float l = (float)((left + (1 << 22)) >> 23) * (1.0f / 8388608.0f), r = (float)((right + (1 << 22)) >> 23) * (1.0f / 8388608.0f);
		float peak = std::max(fabsf(l), fabsf(r));
		out[i * 2] = delayed[limiterAt][0];
		out[i * 2 + 1] = delayed[limiterAt][1];
		delayed[limiterAt][0] = l;
		delayed[limiterAt][1] = r;
		wanted[limiterAt] = peak > CEILING ? CEILING / peak : 1.0f;
		limiterAt = (limiterAt + 1) % AHEAD;
		float lowest = 1.0f;
		for (float w : wanted) lowest = std::min(lowest, w);
		// down within the look-ahead, back up over a tenth of a second
		if (lowest < limiterGain) limiterGain += (lowest - limiterGain) * 0.12f;
		else limiterGain += (lowest - limiterGain) * 0.0002f;
		out[i * 2] = std::clamp(out[i * 2] * limiterGain, -1.0f, 1.0f);
		out[i * 2 + 1] = std::clamp(out[i * 2 + 1] * limiterGain, -1.0f, 1.0f);
		if (s_statsOn && limiterGain < 0.999f) s_stats.limited++;
	}
	if (s_statsOn) {
		for (int i = 0; i < FRAME * 2; i++) s_stats.peak = std::max(s_stats.peak, fabsf(out[i]));
		for (int bin = 0; bin < BINS; bin++)
			for (int i = 0; i < FRAME; i++) s_stats.peakBins[bin] = std::max(s_stats.peakBins[bin], fabsf(bins[bin][i]));
		s_stats.frames++;
	}
}

FILE * s_capture;
DWORD s_captured;

void CaptureHeader() {
	DWORD bytes = s_captured * 8;
	struct {
		char riff[4];
		DWORD size;
		char wave[4], fmt[4];
		DWORD fmtSize;
		WORD tag, channels;
		DWORD rate, byteRate;
		WORD align, bits;
		char data[4];
		DWORD dataSize;
	} header = { { 'R', 'I', 'F', 'F' }, 36 + bytes, { 'W', 'A', 'V', 'E' }, { 'f', 'm', 't', ' ' }, 16, 3, 2, RATE, RATE * 8, 8, 32,
		{ 'd', 'a', 't', 'a' }, bytes };
	fseek(s_capture, 0, SEEK_SET);
	fwrite(&header, sizeof header, 1, s_capture);
	fseek(s_capture, 0, SEEK_END);
	fflush(s_capture);
}

// A block of the output.
void Mix(float * out) {
	LARGE_INTEGER start, end, frequency;
	QueryPerformanceCounter(&start);
	for (int frame = 0; frame < FRAMES_A_BLOCK; frame++) Frame(out + frame * FRAME * 2);
	QueryPerformanceCounter(&end);
	QueryPerformanceFrequency(&frequency);
	if (s_capture) {
		fwrite(out, sizeof(float), BLOCK * 2, s_capture);
		s_captured += BLOCK;
		if (s_captured % RATE < (DWORD)BLOCK) CaptureHeader();
	}
	if (s_statsOn) {
		s_stats.seconds += (double)(end.QuadPart - start.QuadPart) / frequency.QuadPart;
		if (s_stats.frames >= 1500 * 2) {
			char text[256] = "";
			for (int bin = 0; bin < 11; bin++) sprintf(text + strlen(text), " %.2f", s_stats.peakBins[bin]);
			HostLog("sound: peak %.3f, %.1f + %.1f 3D voices, %.0f instructions a frame, %.1f%% of a processor, limiter on %.1f%%; bins%s", s_stats.peak,
				(double)s_stats.voices / s_stats.frames, (double)s_stats.voices3D / s_stats.frames,
				(double)s_stats.instructions / s_stats.frames, s_stats.seconds / (s_stats.frames / 1500.0) * 100.0,
				s_stats.limited * 100.0 / (s_stats.frames * FRAME), text);
			s_stats = {};
		}
	}
}

unsigned __stdcall MixerThread(void *) {
	// the multimedia scheduler's Pro Audio class keeps this thread running on time when other work is heavy, and
	// Windows 11 does not throttle it with the window in the background
	if (HMODULE avrt = LoadLibraryA("avrt.dll")) {
		auto set = (HANDLE (WINAPI *)(LPCSTR, LPDWORD))GetProcAddress(avrt, "AvSetMmThreadCharacteristicsA");
		DWORD task = 0;
		if (set) set("Pro Audio", &task);
	}
	HANDLE done = CreateEventA(nullptr, FALSE, FALSE, nullptr);
	// 32-bit float to the device: the 24 bits of the console's mix are kept whole
	WAVEFORMATEX format = { 3 /* WAVE_FORMAT_IEEE_FLOAT */, 2, RATE, RATE * 8, 8, 32, 0 };
	HWAVEOUT device = nullptr;
	// JSRF_MUTE=1 (tools/test.py): no device, as without one; the mixer still runs at its pace
	bool muted = getenv("JSRF_MUTE") && atoi(getenv("JSRF_MUTE"));
	bool silent = muted;
	bool pcm16 = false;
	if (!silent && waveOutOpen(&device, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
		format = { WAVE_FORMAT_PCM, 2, RATE, RATE * 4, 4, 16, 0 };
		pcm16 = true;
		silent = waveOutOpen(&device, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR;
	}
	static float samples[BLOCKS][BLOCK * 2];
	static SHORT samples16[BLOCKS][BLOCK * 2];
	WAVEHDR headers[BLOCKS] = {};
	if (!silent)
		for (int i = 0; i < BLOCKS; i++) {
			headers[i].lpData = pcm16 ? (LPSTR)samples16[i] : (LPSTR)samples[i];
			headers[i].dwBufferLength = pcm16 ? sizeof samples16[i] : sizeof samples[i];
			waveOutPrepareHeader(device, &headers[i], sizeof(WAVEHDR));
			headers[i].dwFlags |= WHDR_DONE;
		}
	LARGE_INTEGER frequency, last;
	QueryPerformanceFrequency(&frequency);
	QueryPerformanceCounter(&last);
	double owed = 0;
	int depth = FIRST_DEPTH;
	for (;;) {
		if (silent) {
			// without a device the cursors still have to move, at the device's pace
			Sleep(5);
			LARGE_INTEGER now;
			QueryPerformanceCounter(&now);
			owed = std::min(owed + (double)(now.QuadPart - last.QuadPart) / frequency.QuadPart * RATE, (double)BLOCK * 8);
			last = now;
			for (; owed >= BLOCK; owed -= BLOCK) Mix(samples[0]);
			continue;
		}
		// the device ran dry when every block was done before this wake: a hole in the sound
		{
			int done = 0;
			for (int i = 0; i < depth; i++) done += (headers[i].dwFlags & WHDR_DONE) != 0;
			static int starved, wakes, worstDone;
			static LARGE_INTEGER reported;
			wakes++;
			worstDone = std::max(worstDone, done);
			if (done == depth && wakes > BLOCKS + 2) {
				starved++;
				if (depth < BLOCKS) {
					depth += 2;
					HostLog("sound underrun: the device ran dry, the queue is %d ms now", depth * 10);
				}
			}
			LARGE_INTEGER now;
			QueryPerformanceCounter(&now);
			if (!reported.QuadPart) reported = now;
			if ((now.QuadPart - reported.QuadPart) / (double)frequency.QuadPart >= 5) {
				if (starved) HostLog("sound underrun: the device ran dry %d times in 5 s (%d wakes, at most %d of %d blocks waiting)", starved, wakes, worstDone, depth);
				starved = wakes = worstDone = 0;
				reported = now;
			}
		}
		for (int i = 0; i < depth; i++)
			if (headers[i].dwFlags & WHDR_DONE) {
				headers[i].dwFlags &= ~WHDR_DONE;
				Mix(samples[i]);
				if (pcm16)
					for (int s = 0; s < BLOCK * 2; s++) samples16[i][s] = (SHORT)lrintf(std::clamp(samples[i][s], -1.0f, 1.0f) * 32767.0f);
				waveOutWrite(device, &headers[i], sizeof(WAVEHDR));
			}
		WaitForSingleObject(done, 20);
	}
}

void Start() {
	if (s_started) return;
	s_started = true;
	InitializeCriticalSection(&s_lock);
	BuildSinc();
	// JSRF_SOUNDSTATS=1: the mix's levels and cost to the log every two seconds; JSRF_SOUNDDUMP=file: the output as a WAV
	s_statsOn = getenv("JSRF_SOUNDSTATS") && atoi(getenv("JSRF_SOUNDSTATS"));
	if (const char * path = getenv("JSRF_SOUNDDUMP")) {
		s_capture = fopen(path, "wb");
		if (s_capture) CaptureHeader();
	}
	HANDLE thread = (HANDLE)_beginthreadex(nullptr, 0, MixerThread, nullptr, 0, nullptr);
	SetThreadPriority(thread, THREAD_PRIORITY_TIME_CRITICAL);
}

// A call the mixer does not model, once in the log.
void Once(const char * what) {
	static std::vector<const char *> seen;
	if (std::find(seen.begin(), seen.end(), what) != seen.end()) return;
	seen.push_back(what);
	HostLog("sound: %s", what);
}

}  // namespace

static int s_directSound;

extern "C" {

HRESULT __stdcall DirectSoundCreate(const void *, void ** out, void *) {
	Start();
	*out = &s_directSound;
	return S_OK;
}

void __stdcall DirectSoundDoWork() {}
void __stdcall DirectSoundUseFullHRTF() {}

ULONG __stdcall IDirectSound_AddRef(void *) { return 2; }
ULONG __stdcall IDirectSound_Release(void *) { return 1; }

HRESULT __stdcall IDirectSound_CreateSoundBuffer(void *, const BufferDesc * desc, Buffer ** out, void *) {
	Buffer * b = new Buffer;
	b->flags = desc->flags;
	if (desc->format) {
		b->tag = desc->format->wFormatTag;
		b->channels = desc->format->nChannels ? desc->format->nChannels : 1;
		b->rate = desc->format->nSamplesPerSec;
		b->bits = desc->format->wBitsPerSample;
		// each kind of buffer once, in the log
		static std::vector<DWORD> seen;
		DWORD kind = (DWORD)b->tag << 24 ^ (DWORD)b->channels << 20 ^ (DWORD)b->bits << 14 ^ b->rate ^ (b->flags & CTRL3D) << 27;
		if (std::find(seen.begin(), seen.end(), kind) == seen.end()) {
			seen.push_back(kind);
			HostEvent("sound buffer: format %u, %u channels, %u Hz, %u bits, flags %X%s", b->tag, b->channels, b->rate, b->bits, b->flags,
				desc->mixBins ? ", its own mix bins" : "");
		}
	}
	if (b->flags & SUBMIX) Once("a submix buffer, which the mixer does not have: it plays nothing");
	// CDirectSoundVoiceSettings::Initialize
	b->headroom = (b->flags & SUBMIX) ? 0 : Is3D(*b) ? 0 : 600;
	SetMixBins(*b, desc->mixBins);
	b->pitch = CalculatePitch(b->rate);
	b->volume = 0 - (LONG)b->headroom;
	b->params3D = { sizeof(Buffer3DParameters), {}, {}, 360, 360, { 0.0f, 0.0f, 1.0f }, 0, 1.0f, 1e+09f, 0, 1.0f, 1.0f, 1.0f };
	b->i3dl2 = { 0, 0, 0, 0, 0.0f, 0, 0.0f, 0, 0.25f };
	b->parameterMask = Is3D(*b) ? CALC_POSITION : 0;
	ConvertVolumes(*b);
	ConvertPitch(*b);
	if (desc->bytes) {
		b->owned.assign(desc->bytes, 0);
		b->data = b->owned.data();
		b->bytes = desc->bytes;
	}
	Locked lock;
	s_buffers.push_back(b);
	*out = b;
	return S_OK;
}

ULONG __stdcall IDirectSoundBuffer_AddRef(Buffer * b) { return InterlockedIncrement(&b->refs); }

ULONG __stdcall IDirectSoundBuffer_Release(Buffer * b) {
	LONG refs = InterlockedDecrement(&b->refs);
	if (!refs) {
		Locked lock;
		s_buffers.erase(std::remove(s_buffers.begin(), s_buffers.end(), b), s_buffers.end());
		delete b;
	}
	return refs;
}

HRESULT __stdcall IDirectSoundBuffer_SetBufferData(Buffer * b, void * data, DWORD bytes) {
	Locked lock;
	b->data = (BYTE *)data;
	b->bytes = data ? bytes : 0;
	b->cursor = 0;
	b->fraction = 0;
	b->primed = false;
	b->loopStart = b->loopLength = 0;
	if (!data) b->playing = false;
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_Lock(Buffer * b, DWORD offset, DWORD bytes, void ** first, DWORD * firstBytes,
                                          void ** second, DWORD * secondBytes, DWORD flags) {
	if (!b->data || !b->bytes) return E_FAIL;
	if (flags & 2) {
		offset = 0;
		bytes = b->bytes;
	}
	offset %= b->bytes;
	bytes = std::min(bytes, b->bytes);
	DWORD head = std::min(bytes, b->bytes - offset);
	*first = b->data + offset;
	*firstBytes = head;
	if (second) *second = bytes > head ? b->data : nullptr;
	if (secondBytes) *secondBytes = bytes - head;
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_Unlock(Buffer *, void *, DWORD, void *, DWORD) { return S_OK; }

HRESULT __stdcall IDirectSoundBuffer_Play(Buffer * b, DWORD, DWORD, DWORD flags) {
	Locked lock;
	if (flags & 2) {
		b->cursor = 0;
		b->fraction = 0;
		b->primed = false;
	}
	b->looping = (flags & 1) != 0;
	if (!b->playing) {
		// the voice starts: its registers from the settings, its filters empty
		b->playing = true;
		b->primed = false;
		b->gainsSet = false;
		memset(b->hrtfHistory, 0, sizeof b->hrtfHistory);
		b->directState = b->reverbState = 0;
		if (Is3D(*b)) {
			b->parameterMask |= s_listenerMask;
			Commit3d(*b, true);
		} else {
			ConvertVolumes(*b);
			ConvertPitch(*b);
		}
	}
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_Stop(Buffer * b) {
	Locked lock;
	b->playing = false;
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_GetStatus(Buffer * b, DWORD * status) {
	*status = b->playing ? (b->looping ? 5 : 1) : 0;
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_GetCurrentPosition(Buffer * b, DWORD * play, DWORD * write) {
	Locked lock;
	DWORD at = b->bytes ? ByteAt(*b, b->cursor) % b->bytes : 0;
	if (play) *play = at;
	// what the mixer has taken but waveOut has not played lies between the cursors
	DWORD ahead = b->playing ? ByteAt(*b, (long long)(pow(2.0, b->pitchRegister / 4096.0) * BLOCK)) : 0;
	if (write) *write = b->bytes ? (at + ahead) % b->bytes : 0;
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetCurrentPosition(Buffer * b, DWORD bytes) {
	Locked lock;
	b->cursor = Frames(*b, bytes);
	b->fraction = 0;
	b->primed = false;
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetLoopRegion(Buffer * b, DWORD start, DWORD length) {
	Locked lock;
	b->loopStart = start;
	b->loopLength = length;
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetFrequency(Buffer * b, DWORD frequency) {
	Locked lock;
	b->pitch = CalculatePitch(frequency ? frequency : b->rate);
	ConvertPitch(*b);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetVolume(Buffer * b, LONG volume) {
	Locked lock;
	b->volume = volume - (LONG)b->headroom;
	ConvertVolumes(*b);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetHeadroom(Buffer * b, DWORD headroom) {
	Locked lock;
	b->volume += (LONG)b->headroom - (LONG)headroom;
	b->headroom = headroom;
	ConvertVolumes(*b);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetMixBins(Buffer * b, const MixBins * bins) {
	Locked lock;
	if (bins && (bins->count > 8 || !bins->pairs)) Once("SetMixBins with a list the mixer cannot read");
	SetMixBins(*b, bins);
	ConvertVolumes(*b);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetAllParameters(Buffer * b, const Buffer3DParameters * p, DWORD apply) {
	if (!p || p->size != sizeof(Buffer3DParameters)) return E_INVALIDARG;
	Locked lock;
	b->params3D = *p;
	Changed3d(*b, CALC_POSITION, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetConeAngles(Buffer * b, DWORD inside, DWORD outside, DWORD apply) {
	Locked lock;
	b->params3D.insideConeAngle = inside;
	b->params3D.outsideConeAngle = outside;
	Changed3d(*b, CALC_CONE, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetConeOrientation(Buffer * b, float x, float y, float z, DWORD apply) {
	Locked lock;
	b->params3D.coneOrientation = { x, y, z };
	Changed3d(*b, CALC_DIRECTION | CALC_CONE, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetConeOutsideVolume(Buffer * b, LONG volume, DWORD apply) {
	Locked lock;
	b->params3D.coneOutsideVolume = volume;
	Changed3d(*b, CALC_CONE, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetMinDistance(Buffer * b, float distance, DWORD apply) {
	Locked lock;
	b->params3D.minDistance = distance;
	Changed3d(*b, CALC_DISTANCE, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetMaxDistance(Buffer * b, float distance, DWORD apply) {
	Locked lock;
	b->params3D.maxDistance = distance;
	Changed3d(*b, CALC_DISTANCE, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetMode(Buffer * b, DWORD mode, DWORD apply) {
	Locked lock;
	b->params3D.mode = mode;
	Changed3d(*b, 0, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetPosition(Buffer * b, float x, float y, float z, DWORD apply) {
	Locked lock;
	b->params3D.position = { x, y, z };
	Changed3d(*b, CALC_POSITION, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetVelocity(Buffer * b, float x, float y, float z, DWORD apply) {
	Locked lock;
	b->params3D.velocity = { x, y, z };
	Changed3d(*b, CALC_DOPPLER, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetDistanceFactor(Buffer * b, float factor, DWORD apply) {
	Locked lock;
	b->params3D.distanceFactor = factor;
	Changed3d(*b, CALC_FRONTREAR | CALC_DOPPLER, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetDopplerFactor(Buffer * b, float factor, DWORD apply) {
	Locked lock;
	b->params3D.dopplerFactor = factor;
	Changed3d(*b, CALC_DOPPLER, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetRolloffFactor(Buffer * b, float factor, DWORD apply) {
	Locked lock;
	b->params3D.rolloffFactor = factor;
	Changed3d(*b, CALC_DISTANCE, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetI3DL2Source(Buffer * b, const I3dl2Buffer * p, DWORD apply) {
	if (!p) return E_INVALIDARG;
	Locked lock;
	b->i3dl2 = *p;
	Changed3d(*b, CALC_I3DL2SOURCE, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetEG(Buffer *, const DWORD * desc) {
	static int logged;
	if (desc && logged++ < 8)
		HostLog("sound: SetEG %u mode %u delay %u attack %u hold %u decay %u release %u sustain %u pitch %d cutoff %d",
			desc[0], desc[1], desc[2], desc[3], desc[4], desc[5], desc[6], desc[7], (int)desc[8], (int)desc[9]);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetLFO(Buffer *, const DWORD * desc) {
	static int logged;
	if (desc && logged++ < 8)
		HostLog("sound: SetLFO %u delay %u delta %u pitch %d cutoff %d amplitude %d", desc[0], desc[1], desc[2], (int)desc[3],
			(int)desc[4], (int)desc[5]);
	return S_OK;
}

HRESULT __stdcall IDirectSoundBuffer_SetFilter(Buffer *, const DWORD * desc) {
	static int logged;
	if (desc && logged++ < 8)
		HostLog("sound: SetFilter mode %u q %u coefficients %u %u %u %u", desc[0], desc[1], desc[2], desc[3], desc[4], desc[5]);
	return S_OK;
}

HRESULT __stdcall IDirectSound_SetAllParameters(void *, const Listener3DParameters * p, DWORD apply) {
	if (!p || p->size != sizeof(Listener3DParameters)) return E_INVALIDARG;
	Locked lock;
	s_listener = *p;
	ChangedListener(CALC_POSITION, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSound_SetPosition(void *, float x, float y, float z, DWORD apply) {
	Locked lock;
	s_listener.position = { x, y, z };
	ChangedListener(CALC_POSITION, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSound_SetVelocity(void *, float x, float y, float z, DWORD apply) {
	Locked lock;
	s_listener.velocity = { x, y, z };
	ChangedListener(CALC_DOPPLER, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSound_SetOrientation(void *, float fx, float fy, float fz, float tx, float ty, float tz, DWORD apply) {
	Locked lock;
	s_listener.orientFront = { fx, fy, fz };
	s_listener.orientTop = { tx, ty, tz };
	ChangedListener(CALC_LEFTRIGHT | CALC_DISTANCE | CALC_FRONTREAR, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSound_SetDistanceFactor(void *, float factor, DWORD apply) {
	Locked lock;
	s_listener.distanceFactor = factor;
	ChangedListener(CALC_FRONTREAR | CALC_DOPPLER, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSound_SetDopplerFactor(void *, float factor, DWORD apply) {
	Locked lock;
	s_listener.dopplerFactor = factor;
	ChangedListener(CALC_DOPPLER, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSound_SetRolloffFactor(void *, float factor, DWORD apply) {
	Locked lock;
	s_listener.rolloffFactor = factor;
	ChangedListener(CALC_DISTANCE, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSound_SetI3DL2Listener(void *, const I3dl2Listener * p, DWORD apply) {
	if (!p) return E_INVALIDARG;
	Locked lock;
	if (s_reverbIndex == NOT_USED) return 0x88780032;  // DSERR_INVALIDCALL: no reverb in the image
	s_listenerI3dl2 = *p;
	ChangedListener(CALC_I3DL2SOURCE | CALC_I3DL2LISTENER, apply);
	return S_OK;
}

HRESULT __stdcall IDirectSound_CommitDeferredSettings(void *) {
	Locked lock;
	CommitAll();
	return S_OK;
}

HRESULT __stdcall IDirectSound_Compact(void *) { return S_OK; }
HRESULT __stdcall IDirectSound_SetCooperativeLevel(void *, void *, DWORD) { return S_OK; }

HRESULT __stdcall IDirectSound_SetEffectData(void *, DWORD index, DWORD offset, const void * data, DWORD bytes, DWORD apply) {
	Locked lock;
	return SetEffectData(index, offset, data, bytes, (apply & 1) != 0) ? S_OK : 0x88780032;
}

HRESULT __stdcall IDirectSound_GetEffectData(void *, DWORD index, DWORD offset, void * data, DWORD bytes) {
	Locked lock;
	if (GetEffectData(index, offset, data, bytes)) return S_OK;
	memset(data, 0, bytes);
	return 0x88780032;
}

// The effects image is a program for the console's sound processor, which runs it here too.
HRESULT __stdcall IDirectSound_DownloadEffectsImage(void *, const void * image, DWORD size, const DWORD * locations, void ** description) {
	Locked lock;
	s_reverbIndex = locations ? locations[0] : NOT_USED;
	s_crosstalkIndex = locations ? locations[1] : NOT_USED;
	if (!image || !DownloadImage((const BYTE *)image, size)) {
		HostLog("sound: the effects image could not be read (%u bytes)", size);
		s_gpLoaded = false;
		static EffectImageDesc empty;
		if (description) *description = &empty;
		return S_OK;
	}
	if (description) *description = &s_imageDesc;
	return S_OK;
}

HRESULT __stdcall IDirectSound_GetCaps(void *, DWORD * caps) {
	caps[0] = 192;
	caps[1] = 64;
	caps[2] = 2047;
	caps[3] = 0;
	return S_OK;
}

HRESULT __stdcall IDirectSound_GetSpeakerConfig(void *, DWORD * config) {
	*config = 0;
	return S_OK;
}

}

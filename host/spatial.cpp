// Where a sound is heard from.
//
// The mixer (host/sound.cpp) has each 3D sound as one channel with a direction from the listener, and this places it
// for the output there is:
//
// - Two speakers. The sound is panned between them at equal power by how far to the side it is, as far as the speaker
//   itself for one straight to the side. Ahead, behind, above and below are one.
//
// - Headphones. Each ear hears the sound through the filter a head makes of a sound from that direction (host/hrtf.h:
//   the ear turned to it louder and brighter, the far one shadowed), the far ear later by the time the sound takes
//   round the head. A sound straight ahead is the sound itself at half its power in each ear, as two speakers have one
//   panned to the middle; behind it is duller, and at a side or above brighter (tools/hrtf.py says by how much, and
//   why not by all a head does). The filter is mixed from the four of the table about the direction, and a frame
//   begins with the last frame's filter and ends with its own.
//
// - The speakers of a 5.1 or a 7.1 system, in a ring around the listener. A sound plays in the two speakers its
//   direction lies between, at the gains whose sum of the two speakers' directions points at it (vector base amplitude
//   panning), brought to a power of one. On a speaker it is in that speaker alone, and it moves between speakers
//   without a step. As far as a sound is above or below the ring it plays in all of them, at equal power in each.
//
// A sound follows its direction over some 20 ms, so that the game's steps of it (60 to 480 a second) are a glide.
// What follows is the direction as a vector that may be shorter than one: the shorter, the less the sound has a
// direction, and with none it is the same in both ears or in every speaker about the listener. The mixer shortens it
// for a sound close to the listener's head, and it is short for a moment when a sound jumps to the other side, which
// then passes through the listener and not round them.
//
// The game's own six channels (what is not 3D: the music and menu sounds in the front pair, and what the effects
// image makes of them and of the reverb in all six) go to two speakers or headphones folded as the console's encoder
// folds them for a stereo television, and to speakers as five sounds at the places a 5.1 system has them, the low
// frequency channel to the output's own.
#include <math.h>
#include <string.h>
#include <algorithm>
#include "spatial.h"
#include "hrtf.h"

namespace spatial {

namespace {

constexpr float PI = 3.14159265358979f, ROOT_HALF = 0.70710678f;
constexpr float FOLLOW = 0.0328f;   // of the way to where the sound is, each frame of 2/3 ms: 20 ms
constexpr int RATE = 48000;
static_assert(TAPS == hrtf::TAPS);
static_assert(LINE >= TAPS - 1 + (int)(hrtf::DELAY * 1e-6f * RATE * (PI / 2 + 1.0f)) + 1);

struct Vec {
	float x, y, z;   // to the right, up, ahead
};

Vec operator*(Vec a, float s) { return { a.x * s, a.y * s, a.z * s }; }
float Length(Vec a) { return sqrtf(a.x * a.x + a.y * a.y + a.z * a.z); }

// Where each channel's speaker stands, in degrees to the right of straight ahead, in the order a stream has them: the
// front pair, the centre, the low frequency one (which has no place), the back pair, and 7.1's side pair. LFE is that
// one's channel, CENTRE the centre's.
constexpr int CENTRE = 2, LFE = 3;
constexpr float PLACES_51[6] = { -30, 30, 0, 0, -110, 110 }, PLACES_71[8] = { -30, 30, 0, 0, -150, 150, -90, 90 };

Output s_output = STEREO;
int s_channels = 2;
unsigned s_generation = 1;      // a new one with every output: what a source kept for the last is of no use
int s_ring[MAX_CHANNELS];       // the channels of the speakers about the listener, from the left round by the front
int s_ringCount;
float s_sine[MAX_CHANNELS], s_cosine[MAX_CHANNELS];   // of each channel's place
float s_bed[MAX_CHANNELS][6];   // the gain of each of the game's six channels in each of the output's

// The power of a sound from a direction (of length one) in each channel: one in all.
void Pan(Vec direction, float power[MAX_CHANNELS]) {
	// the two speakers beside each other the direction lies between are those with no gain below zero
	int left = 0, right = 0;
	float best = -1e9f, gains[2] = {};
	for (int i = 0; i < s_ringCount; i++) {
		int a = s_ring[i], b = s_ring[(i + 1) % s_ringCount];
		float across = s_sine[b] * s_cosine[a] - s_cosine[b] * s_sine[a];
		float ga = (s_sine[b] * direction.z - s_cosine[b] * direction.x) / across;
		float gb = (s_cosine[a] * direction.x - s_sine[a] * direction.z) / across;
		if (std::min(ga, gb) > best) best = std::min(ga, gb), left = a, right = b, gains[0] = ga, gains[1] = gb;
	}
	float ga = std::max(gains[0], 0.0f), gb = std::max(gains[1], 0.0f);
	float above = direction.y * direction.y, sum = ga * ga + gb * gb + above;
	for (int i = 0; i < s_ringCount; i++) power[s_ring[i]] = above / sum / s_ringCount;
	power[left] += ga * ga / sum;
	power[right] += gb * gb / sum;
}

// The ring, and the gains of the game's channels, for speakers about the listener.
void ConfigureSpeakers() {
	const float * places = s_output == FIVE_ONE ? PLACES_51 : PLACES_71;
	s_ringCount = 0;
	for (int c = 0; c < s_channels; c++) {
		s_sine[c] = sinf(places[c] * (PI / 180.0f)), s_cosine[c] = cosf(places[c] * (PI / 180.0f));
		if (c != LFE) s_ring[s_ringCount++] = c;
	}
	std::sort(s_ring, s_ring + s_ringCount, [&](int a, int b) { return places[a] < places[b]; });
	memset(s_bed, 0, sizeof s_bed);
	s_bed[LFE][LFE] = 1.0f;
	// the game's channels at the places a 5.1 system has them
	for (int from = 0; from < 6; from++) {
		if (from == LFE) continue;
		float power[MAX_CHANNELS] = {};
		Pan({ sinf(PLACES_51[from] * (PI / 180.0f)), 0.0f, cosf(PLACES_51[from] * (PI / 180.0f)) }, power);
		for (int c = 0; c < s_channels; c++) s_bed[c][from] = sqrtf(power[c]);
	}
}

// Each ear's filter and delay (in samples) for a sound heard at vector: the head's for its direction by as much as it
// has one (its length), the sound as it is for the rest.
void Ears(Vec vector, float filters[2][TAPS], int delays[2]) {
	memset(filters, 0, 2 * TAPS * sizeof(float));
	float length = std::min(Length(vector), 1.0f);
	int toward = vector.x >= 0.0f ? 1 : 0;   // the right ear is the second channel
	if (length > 1e-6f) {
		Vec d = vector * (1.0f / Length(vector));
		float azimuth = fabsf(atan2f(d.x, d.z)) * (180.0f / PI), elevation = asinf(std::clamp(d.y, -1.0f, 1.0f)) * (180.0f / PI);
		float e = std::clamp((elevation - hrtf::ELEVATION_FIRST) / hrtf::ELEVATION_STEP, 0.0f, (float)(hrtf::ELEVATIONS - 1));
		float a = std::clamp(azimuth / hrtf::AZIMUTH_STEP, 0.0f, (float)(hrtf::AZIMUTHS - 1));
		int e0 = std::min((int)e, hrtf::ELEVATIONS - 2), a0 = std::min((int)a, hrtf::AZIMUTHS - 2);
		float te = e - e0, ta = a - a0, scale = length / hrtf::SCALE;
		const float weights[2][2] = { { (1 - te) * (1 - ta) * scale, (1 - te) * ta * scale }, { te * (1 - ta) * scale, te * ta * scale } };
		for (int i = 0; i < 2; i++)
			for (int j = 0; j < 2; j++)
				for (int ear = 0; ear < 2; ear++) {
					const short * from = hrtf::FILTERS[e0 + i][a0 + j][ear];
					float * to = filters[ear ? 1 - toward : toward];
					for (int k = 0; k < TAPS; k++) to[k] += weights[i][j] * from[k];
				}
	}
	filters[0][0] += (1.0f - length) * ROOT_HALF;
	filters[1][0] += (1.0f - length) * ROOT_HALF;
	float side = std::min(fabsf(vector.x), 1.0f);
	delays[toward] = 0;
	delays[1 - toward] = (int)lrintf(hrtf::DELAY * 1e-6f * RATE * (asinf(side) + side));
}

// A frame of the line through a filter, added to out. line is at the frame's first sample.
void Filter(const float * line, const float * filter, int delay, float * out) {
	const float * from = line - delay;
	for (int k = 0; k < TAPS; k++) {
		float weight = filter[k];
		const float * in = from - k;
		for (int i = 0; i < FRAME; i++) out[i] += weight * in[i];
	}
}

}  // namespace

int Channels(Output output) { return output == SEVEN_ONE ? 8 : output == FIVE_ONE ? 6 : 2; }

const char * Name(Output output) {
	return output == SEVEN_ONE ? "7.1" : output == FIVE_ONE ? "5.1" : output == HEADPHONES ? "Headphones" : "Stereo Speakers";
}

void Configure(Output output) {
	s_output = output;
	s_channels = Channels(output);
	s_generation++;
	if (output == FIVE_ONE || output == SEVEN_ONE) ConfigureSpeakers();
}

Output Current() { return s_output; }

void Render(Source & s, const float * in, const float where[3], float out[MAX_CHANNELS][FRAME]) {
	bool fresh = s.generation != s_generation, moved = fresh;
	if (fresh) {
		s = {};
		s.generation = s_generation;
		memcpy(s.vector, where, sizeof s.vector);
	} else {
		float left = 0.0f;
		for (int i = 0; i < 3; i++) left += (where[i] - s.vector[i]) * (where[i] - s.vector[i]);
		if (left > 1e-8f) {
			for (int i = 0; i < 3; i++) s.vector[i] += (where[i] - s.vector[i]) * FOLLOW;
			moved = true;
		} else if (left > 0.0f) {
			memcpy(s.vector, where, sizeof s.vector);
			moved = true;
		}
	}
	Vec vector = { s.vector[0], s.vector[1], s.vector[2] };
	float length = Length(vector);
	if (length > 1.0f) vector = vector * (1.0f / length), length = 1.0f;

	if (s_output == HEADPHONES) {
		memmove(s.line, s.line + FRAME, LINE * sizeof(float));
		memcpy(s.line + LINE, in, FRAME * sizeof(float));
		float before[2][FRAME] = {};
		if (fresh) Ears(vector, s.filters, s.delays);
		for (int ear = 0; ear < 2; ear++) Filter(s.line + LINE, s.filters[ear], s.delays[ear], before[ear]);
		if (moved && !fresh) {
			float after[2][FRAME] = {};
			Ears(vector, s.filters, s.delays);
			for (int ear = 0; ear < 2; ear++) {
				Filter(s.line + LINE, s.filters[ear], s.delays[ear], after[ear]);
				for (int i = 0; i < FRAME; i++) out[ear][i] += before[ear][i] + (after[ear][i] - before[ear][i]) * ((i + 1) * (1.0f / FRAME));
			}
		} else {
			for (int ear = 0; ear < 2; ear++)
				for (int i = 0; i < FRAME; i++) out[ear][i] += before[ear][i];
		}
		return;
	}

	float gains[MAX_CHANNELS] = {};
	if (!moved) {
		memcpy(gains, s.gains, sizeof gains);
	} else if (s_output == STEREO) {
		float angle = (std::clamp(vector.x, -1.0f, 1.0f) + 1.0f) * (PI / 4);
		gains[0] = cosf(angle), gains[1] = sinf(angle);
	} else {
		float power[MAX_CHANNELS] = {};
		if (length > 1e-6f) Pan(vector * (1.0f / length), power);
		// with no direction it is in every speaker but the centre one, which the pair beside it stands for
		for (int c = 0; c < s_channels; c++) gains[c] = sqrtf(length * power[c] + (c == LFE || c == CENTRE ? 0.0f : (1.0f - length) / (s_ringCount - 1)));
	}
	for (int c = 0; c < s_channels; c++) {
		float gain = fresh ? gains[c] : s.gains[c], step = (gains[c] - gain) * (1.0f / FRAME);
		s.gains[c] = gains[c];
		if (gain == 0.0f && step == 0.0f) continue;
		float * to = out[c];
		for (int i = 0; i < FRAME; i++) {
			gain += step;
			to[i] += in[i] * gain;
		}
	}
}

void Bed(const float speakers[6][FRAME], float out[MAX_CHANNELS][FRAME]) {
	if (s_output == STEREO || s_output == HEADPHONES) {
		// the encode processor's stereo downmix: the centre and a surround at -3 dB to each side, the low frequency
		// channel left out
		for (int i = 0; i < FRAME; i++) {
			out[0][i] += speakers[0][i] + (speakers[2][i] + speakers[4][i]) * ROOT_HALF;
			out[1][i] += speakers[1][i] + (speakers[2][i] + speakers[5][i]) * ROOT_HALF;
		}
		return;
	}
	for (int c = 0; c < s_channels; c++)
		for (int from = 0; from < 6; from++) {
			float gain = s_bed[c][from];
			if (gain == 0.0f) continue;
			for (int i = 0; i < FRAME; i++) out[c][i] += speakers[from][i] * gain;
		}
}

}

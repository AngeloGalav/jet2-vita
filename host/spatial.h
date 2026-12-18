// Where a sound is heard from (host/spatial.cpp): the mixer's 3D sounds placed for whatever plays them, two speakers,
// headphones or any ring or dome of speakers, and the game's own six speaker channels brought to the same output.
#pragma once
#include <stdint.h>

namespace spatial {

constexpr int MAX_CHANNELS = 24, FRAME = 32;   // the most channels of an output; the samples of the mixer's frame
constexpr int TAPS = 48, LINE = 80;            // of a filter of the head's (host/hrtf.h); the samples a source keeps for them

// A speaker: degrees to the right of straight ahead and degrees up, or the low frequency one, which has no place.
struct Speaker {
	float azimuth, elevation;
	bool lfe;
};

enum Kind {
	STEREO,       // two speakers in front: a sound is panned between them by how far to the side it is
	HEADPHONES,   // the two ears: a sound through the head's filters of its direction
	SPEAKERS      // speakers around the listener: a sound in the three nearest its direction
};

// An output. mask has a bit for each speaker as Windows numbers them (FromMask), in the order of the channels, or is 0
// for speakers that are placed by the player (Parse).
struct Layout {
	Kind kind = STEREO;
	int channels = 2;
	uint32_t mask = 3;
	Speaker speakers[MAX_CHANNELS] = { { -30.0f, 0.0f, false }, { 30.0f, 0.0f, false } };
};

Layout FromMask(uint32_t mask);                // the speakers of a Windows channel mask, each at its usual place
bool Parse(const char * text, Layout & out);   // "-30:0,30:0,0:0,lfe,-110:0,110:0": each channel's azimuth:elevation
void Describe(const Layout & layout, char * text, int size);   // "Headphones", "5.1", "7.1.4"
bool Same(const Layout & a, const Layout & b);

// The mixer's thread alone calls these.
void Configure(const Layout & layout);
const Layout & Current();

// What a sound keeps from frame to frame. A voice that starts sets generation to 0.
struct Source {
	unsigned generation = 0;
	float vector[3] = {};          // where it is heard, following where it is
	float gains[MAX_CHANNELS] = {};
	float line[LINE + FRAME] = {};
	float filters[2][TAPS] = {};
	int delays[2] = {};
};

// A frame of a sound added to the output's channels. where is its direction from the listener, as how far to the
// right, up and ahead it is: of length one, or shorter for a sound that is near enough to have less of a direction,
// down to none.
void Render(Source & source, const float * in, const float where[3], float out[MAX_CHANNELS][FRAME]);

// A frame of the game's own six channels (front left and right, centre, low frequency, surround left and right)
// added to the output's.
void Bed(const float speakers[6][FRAME], float out[MAX_CHANNELS][FRAME]);

}

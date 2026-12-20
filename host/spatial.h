// Where a sound is heard from (host/spatial.cpp): the mixer's 3D sounds placed for whatever plays them, two speakers,
// headphones, or the speakers of a 5.1 or a 7.1 system, and the game's own six speaker channels brought to the same
// output.
#pragma once

namespace spatial {

constexpr int MAX_CHANNELS = 8, FRAME = 32;    // the most channels of an output; the samples of the mixer's frame
constexpr int TAPS = 48, LINE = 80;            // of a filter of the head's (host/hrtf.h); the samples a source keeps for them

enum Output {
	STEREO,       // two speakers in front: a sound is panned between them by how far to the side it is
	HEADPHONES,   // the two ears: a sound through the head's filters of its direction
	FIVE_ONE,     // speakers around the listener: a sound in the two nearest its direction
	SEVEN_ONE
};
int Channels(Output output);
const char * Name(Output output);   // "Headphones", "5.1"

// The mixer's thread alone calls these.
void Configure(Output output);
Output Current();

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

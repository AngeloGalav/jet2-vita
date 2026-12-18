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
// - Speakers around the listener, any number at any places. The directions of the speakers are the corners of a hull
//   of triangles about the listener, and a sound plays in the three speakers of the triangle its direction passes
//   through, at the gains whose sum of the three speakers' directions points at it (vector base amplitude panning),
//   brought to a power of one. On a speaker it is in that speaker alone, and it moves between speakers without a step.
//   Where no speaker is, straight below and, without height speakers, straight above, the hull has an imaginary one,
//   and what would play in it plays in the real speakers beside it, at equal power in each: a sound overhead of a
//   ring of speakers is in all of them.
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
// frequency channel to the output's own if it has one.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>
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

Vec operator-(Vec a, Vec b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
Vec operator*(Vec a, float s) { return { a.x * s, a.y * s, a.z * s }; }
float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec Cross(Vec a, Vec b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
float Length(Vec a) { return sqrtf(Dot(a, a)); }

Vec Direction(float azimuth, float elevation) {
	float a = azimuth * (PI / 180.0f), e = elevation * (PI / 180.0f);
	return { sinf(a) * cosf(e), sinf(e), cosf(a) * cosf(e) };
}

Layout s_layout;
unsigned s_generation = 1;   // a new one with every layout: what a source kept for the last is of no use

// The speakers' hull. The points are the speakers that have a place, then the imaginary ones: one straight above and
// one straight below where no speaker is, and one in the middle of each face of the hull that has more than three
// speakers at its corners (four height speakers are one flat face).
constexpr int IMAGINARY = 10;
struct Triangle {
	int points[3];
	Vec inverse[3];   // a direction's gain in each of the three is its product with these
};
Vec s_points[MAX_CHANNELS + IMAGINARY];
int s_channels[MAX_CHANNELS + IMAGINARY];      // a point's channel, or -1 - n for the imaginary point n
int s_pointCount;
std::vector<Triangle> s_triangles;
float s_shares[IMAGINARY][MAX_CHANNELS];       // the share of an imaginary point's power each channel plays
float s_around[MAX_CHANNELS];                  // the gains of a sound with no direction
bool s_pair;                                   // no hull (the speakers are all in front): the front pair alone
int s_left, s_right;
float s_bed[MAX_CHANNELS][6];                  // the gain of each of the game's six channels in each of the output's

// The faces of the convex hull of the points, each its points in order round it. False when the listener is not
// inside the hull.
bool Faces(std::vector<std::vector<int>> & faces) {
	constexpr float FLAT = 1e-4f;
	std::vector<std::vector<int>> seen;
	for (int i = 0; i < s_pointCount; i++)
		for (int j = i + 1; j < s_pointCount; j++)
			for (int k = j + 1; k < s_pointCount; k++) {
				Vec normal = Cross(s_points[j] - s_points[i], s_points[k] - s_points[i]);
				float length = Length(normal);
				if (length < 1e-5f) continue;
				normal = normal * (1.0f / length);
				float offset = Dot(normal, s_points[i]);
				int above = 0, below = 0;
				std::vector<int> face;
				for (int p = 0; p < s_pointCount; p++) {
					float side = Dot(normal, s_points[p]) - offset;
					if (side > FLAT) above++;
					else if (side < -FLAT) below++;
					else face.push_back(p);
				}
				if (above && below) continue;   // the plane cuts through the points: not a face
				if (above) normal = normal * -1.0f, offset = -offset;
				if (offset < 1e-3f) return false;
				if (std::find(seen.begin(), seen.end(), face) != seen.end()) continue;
				seen.push_back(face);
				Vec middle = {};
				for (int p : face) middle = middle - s_points[p] * (-1.0f / face.size());
				Vec u = s_points[face[0]] - middle;
				u = u * (1.0f / Length(u));
				Vec v = Cross(normal, u);
				std::sort(face.begin(), face.end(), [&](int a, int b) {
					Vec da = s_points[a] - middle, db = s_points[b] - middle;
					return atan2f(Dot(da, v), Dot(da, u)) < atan2f(Dot(db, v), Dot(db, u));
				});
				faces.push_back(face);
			}
	return !faces.empty();
}

void AddTriangle(int a, int b, int c) {
	Triangle t = { { a, b, c } };
	Vec pa = s_points[a], pb = s_points[b], pc = s_points[c];
	float volume = Dot(pa, Cross(pb, pc));
	if (fabsf(volume) < 1e-6f) return;
	t.inverse[0] = Cross(pb, pc) * (1.0f / volume);
	t.inverse[1] = Cross(pc, pa) * (1.0f / volume);
	t.inverse[2] = Cross(pa, pb) * (1.0f / volume);
	s_triangles.push_back(t);
}

// The power of a sound from a direction (of length one) in each channel, added to power: one in all.
void Pan(Vec direction, float power[MAX_CHANNELS]) {
	const Triangle * best = nullptr;
	float bestLeast = -1e9f, gains[3] = {};
	for (const Triangle & t : s_triangles) {
		float g[3] = { Dot(t.inverse[0], direction), Dot(t.inverse[1], direction), Dot(t.inverse[2], direction) };
		float least = std::min(g[0], std::min(g[1], g[2]));
		if (least > bestLeast) {   // the triangle the direction passes through is the one with no gain below zero
			bestLeast = least;
			best = &t;
			memcpy(gains, g, sizeof gains);
		}
	}
	if (!best) return;
	float sum = 0.0f;
	for (float & g : gains) {
		g = std::max(g, 0.0f);
		sum += g * g;
	}
	if (sum <= 0.0f) return;
	for (int i = 0; i < 3; i++) {
		float part = gains[i] * gains[i] / sum;
		int channel = s_channels[best->points[i]];
		if (channel >= 0) power[channel] += part;
		else
			for (int c = 0; c < s_layout.channels; c++) power[c] += part * s_shares[-1 - channel][c];
	}
}

// The hull, the shares and the gains of the game's channels, for speakers about the listener.
void ConfigureSpeakers() {
	const Layout & l = s_layout;
	s_pointCount = 0;
	float highest = -90.0f, lowest = 90.0f;
	int placed = 0, centre = -1;
	s_left = s_right = -1;
	for (int c = 0; c < l.channels; c++) {
		const Speaker & s = l.speakers[c];
		if (s.lfe) continue;
		s_points[s_pointCount] = Direction(s.azimuth, s.elevation);
		s_channels[s_pointCount++] = c;
		highest = std::max(highest, s.elevation);
		lowest = std::min(lowest, s.elevation);
		placed++;
		if (fabsf(s.elevation) < 10.0f) {
			if (fabsf(s.azimuth) < 1.0f) centre = c;
			else if (fabsf(s.azimuth) <= 90.0f) {
				// the front pair: the speakers nearest 30 degrees to each side
				int & side = s.azimuth < 0.0f ? s_left : s_right;
				if (side < 0 || fabsf(fabsf(s.azimuth) - 30.0f) < fabsf(fabsf(l.speakers[side].azimuth) - 30.0f)) side = c;
			}
		}
	}
	int real = s_pointCount, imaginary = 0;
	if (highest < 10.0f) {
		s_points[s_pointCount] = { 0.0f, 1.0f, 0.0f };
		s_channels[s_pointCount++] = -1 - imaginary++;
	}
	if (lowest > -10.0f) {
		s_points[s_pointCount] = { 0.0f, -1.0f, 0.0f };
		s_channels[s_pointCount++] = -1 - imaginary++;
	}
	std::vector<std::vector<int>> faces;
	s_pair = !Faces(faces);
	s_triangles.clear();
	memset(s_shares, 0, sizeof s_shares);
	memset(s_around, 0, sizeof s_around);
	memset(s_bed, 0, sizeof s_bed);
	int lfes = 0;
	for (int c = 0; c < l.channels; c++) lfes += l.speakers[c].lfe;
	for (int c = 0; c < l.channels; c++)
		if (l.speakers[c].lfe) s_bed[c][3] = 1.0f / sqrtf((float)lfes);
	if (s_pair) {
		// speakers in front alone (or one alone): the pair as two speakers are, and the game's centre in a centre speaker
		if (s_left < 0 || s_right < 0) s_left = s_right = centre >= 0 ? centre : s_channels[0];
		s_bed[s_left][0] = s_bed[s_right][1] = 1.0f;
		if (centre >= 0) s_bed[centre][2] += 1.0f;
		else s_bed[s_left][2] += ROOT_HALF, s_bed[s_right][2] += ROOT_HALF;
		s_bed[s_left][4] += ROOT_HALF;
		s_bed[s_right][5] += ROOT_HALF;
		return;
	}
	// a face of three points is a triangle; one of more is a fan of triangles about an imaginary point in its middle
	int outer = imaginary;
	std::vector<std::vector<int>> fans;
	for (const std::vector<int> & face : faces) {
		if (face.size() == 3 || imaginary == IMAGINARY) {
			for (size_t m = 1; m + 1 < face.size(); m++) AddTriangle(face[0], face[m], face[m + 1]);
			continue;
		}
		Vec middle = {};
		for (int p : face) middle = middle - s_points[p] * -1.0f;
		s_points[s_pointCount] = middle * (1.0f / Length(middle));
		s_channels[s_pointCount] = -1 - imaginary++;
		for (size_t m = 0; m < face.size(); m++) AddTriangle(s_pointCount, face[m], face[(m + 1) % face.size()]);
		s_pointCount++;
		fans.push_back(face);
	}
	// the power of the point above or below goes to the speakers it shares a triangle with, the same to each; that of
	// a face's middle to the face's corners
	for (int n = 0; n < outer; n++) {
		int beside = 0;
		for (const Triangle & t : s_triangles) {
			bool has = false;
			for (int p : t.points) has |= s_channels[p] == -1 - n;
			if (!has) continue;
			for (int p : t.points)
				if (s_channels[p] >= 0 && !s_shares[n][s_channels[p]]) s_shares[n][s_channels[p]] = 1.0f, beside++;
		}
		for (float & share : s_shares[n]) share /= std::max(beside, 1);
	}
	for (size_t f = 0; f < fans.size(); f++)
		for (int p : fans[f]) {
			float part = 1.0f / fans[f].size();
			if (s_channels[p] >= 0) s_shares[outer + f][s_channels[p]] += part;
			else
				for (int c = 0; c < l.channels; c++) s_shares[outer + f][c] += part * s_shares[-1 - s_channels[p]][c];
		}
	// no direction: every speaker but a centre one, which a pair beside it stands for
	int around = placed - (centre >= 0 && placed > 1);
	for (int p = 0; p < real; p++)
		if (s_channels[p] != centre || placed == 1) s_around[s_channels[p]] = 1.0f / sqrtf((float)around);
	// the game's channels at the places a 5.1 system has them
	static const float places[6] = { -30.0f, 30.0f, 0.0f, 0.0f, -110.0f, 110.0f };
	for (int from = 0; from < 6; from++) {
		if (from == 3) continue;
		float power[MAX_CHANNELS] = {};
		Pan(Direction(places[from], 0.0f), power);
		for (int c = 0; c < l.channels; c++) s_bed[c][from] = sqrtf(power[c]);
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

struct Place {
	const char * name;
	float azimuth, elevation;
};

}  // namespace

// The speakers Windows has a bit for, in its order (which is the order of a stream's channels), each where such a
// speaker usually stands. The pair at the back is the surround pair of a layout with no side pair, and the side pair
// of one with no back pair is; two height speakers are over the listener's sides and four over the corners.
Layout FromMask(uint32_t mask) {
	static const Place places[18] = {
		{ "FL", -30, 0 }, { "FR", 30, 0 }, { "FC", 0, 0 }, { "LFE", 0, 0 }, { "BL", -150, 0 }, { "BR", 150, 0 },
		{ "FLC", -15, 0 }, { "FRC", 15, 0 }, { "BC", 180, 0 }, { "SL", -90, 0 }, { "SR", 90, 0 }, { "TC", 0, 90 },
		{ "TFL", -45, 45 }, { "TFC", 0, 45 }, { "TFR", 45, 45 }, { "TBL", -135, 45 }, { "TBC", 180, 45 }, { "TBR", 135, 45 } };
	Layout l;
	l.kind = SPEAKERS;
	l.mask = mask & 0x3FFFF;
	l.channels = 0;
	bool back = (mask & 0x30) != 0, side = (mask & 0x600) != 0, topBack = (mask & 0x28000) != 0;
	for (int bit = 0; bit < 18 && l.channels < MAX_CHANNELS; bit++) {
		if (!(l.mask & 1u << bit)) continue;
		Speaker s = { places[bit].azimuth, places[bit].elevation, bit == 3 };
		if ((bit == 4 || bit == 5) && !side) s.azimuth = bit == 4 ? -110.0f : 110.0f;
		if ((bit == 9 || bit == 10) && !back) s.azimuth = bit == 9 ? -110.0f : 110.0f;
		if ((bit == 12 || bit == 14) && !topBack) s.azimuth = bit == 12 ? -90.0f : 90.0f;
		l.speakers[l.channels++] = s;
	}
	if (l.mask == 3) l.kind = STEREO;
	return l;
}

// The player's own speakers: a channel after another, each "azimuth:elevation" in degrees (to the right, up) or "lfe".
bool Parse(const char * text, Layout & out) {
	Layout l;
	l.kind = SPEAKERS;
	l.mask = 0;
	l.channels = 0;
	while (*text) {
		if (l.channels >= MAX_CHANNELS) return false;
		Speaker s = {};
		char * end;
		if (!strncmp(text, "lfe", 3)) {
			s.lfe = true;
			end = (char *)text + 3;
		} else {
			s.azimuth = strtof(text, &end);
			if (end == text) return false;
			if (*end == ':') {
				const char * second = end + 1;
				s.elevation = strtof(second, &end);
				if (end == second) return false;
			}
			if (!(fabsf(s.azimuth) <= 180.0f) || !(fabsf(s.elevation) <= 90.0f)) return false;
		}
		l.speakers[l.channels++] = s;
		while (*end == ' ' || *end == '\r' || *end == '\n') end++;
		if (*end == ',') end++;
		else if (*end) return false;
		text = end;
	}
	if (l.channels < 2) return false;
	out = l;
	return true;
}

// "5.1" for five speakers about the listener and the low frequency one, "7.1.4" with four overhead.
void Describe(const Layout & layout, char * text, int size) {
	if (layout.kind != SPEAKERS) {
		snprintf(text, size, layout.kind == HEADPHONES ? "Headphones" : "Stereo Speakers");
		return;
	}
	int level = 0, low = 0, high = 0;
	for (int c = 0; c < layout.channels; c++) {
		const Speaker & s = layout.speakers[c];
		if (s.lfe) low++;
		else if (s.elevation >= 10.0f) high++;
		else level++;
	}
	if (high) snprintf(text, size, "%d.%d.%d", level, low, high);
	else snprintf(text, size, "%d.%d", level, low);
}

bool Same(const Layout & a, const Layout & b) {
	if (a.kind != b.kind || a.channels != b.channels || a.mask != b.mask) return false;
	for (int c = 0; c < a.channels; c++)
		if (a.speakers[c].azimuth != b.speakers[c].azimuth || a.speakers[c].elevation != b.speakers[c].elevation ||
		    a.speakers[c].lfe != b.speakers[c].lfe) return false;
	return true;
}

void Configure(const Layout & layout) {
	s_layout = layout;
	if (s_layout.kind != SPEAKERS) s_layout.channels = 2;
	s_layout.channels = std::clamp(s_layout.channels, 1, MAX_CHANNELS);
	s_generation++;
	if (s_layout.kind == SPEAKERS) ConfigureSpeakers();
}

const Layout & Current() { return s_layout; }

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

	if (s_layout.kind == HEADPHONES) {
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
	} else if (s_layout.kind == STEREO || s_pair) {
		float angle = (std::clamp(vector.x, -1.0f, 1.0f) + 1.0f) * (PI / 4);
		int left = s_layout.kind == STEREO ? 0 : s_left, right = s_layout.kind == STEREO ? 1 : s_right;
		if (left == right) gains[left] = 1.0f;
		else gains[left] = cosf(angle), gains[right] = sinf(angle);
	} else {
		float power[MAX_CHANNELS] = {};
		if (length > 1e-6f) Pan(vector * (1.0f / length), power);
		for (int c = 0; c < s_layout.channels; c++) gains[c] = sqrtf(length * power[c] + (1.0f - length) * s_around[c] * s_around[c]);
	}
	for (int c = 0; c < s_layout.channels; c++) {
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
	if (s_layout.kind != SPEAKERS) {
		// the encode processor's stereo downmix: the centre and a surround at -3 dB to each side, the low frequency
		// channel left out
		for (int i = 0; i < FRAME; i++) {
			out[0][i] += speakers[0][i] + (speakers[2][i] + speakers[4][i]) * ROOT_HALF;
			out[1][i] += speakers[1][i] + (speakers[2][i] + speakers[5][i]) * ROOT_HALF;
		}
		return;
	}
	for (int c = 0; c < s_layout.channels; c++)
		for (int from = 0; from < 6; from++) {
			float gain = s_bed[c][from];
			if (gain == 0.0f) continue;
			for (int i = 0; i < FRAME; i++) out[c][i] += speakers[from][i] * gain;
		}
}

}

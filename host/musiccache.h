// The custom music's cache, shared by the launcher (launcher/launcher.cpp), which encodes the songs, and the game
// (host/music.cpp), which plays what is encoded: each song in custom/music (.mp3, .flac, .wav, in folders too) is
// decoded, brought to 44.1 kHz stereo and encoded as ADX, the standard format of the game's own songs, into
// custom/music/.cache. A cache file's name is a hash of the song's path, size and time and of the encoder's version, so
// a changed song or encoder makes a new one. The encoder and the decoders' code are compiled only where
// MUSICCACHE_ENCODER is defined (the launcher), in the one unit that includes this.
#pragma once
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <atomic>
#include <chrono>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>

#ifdef MUSICCACHE_ENCODER
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_OGG
#include "dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#endif

namespace musiccache {

namespace fs = std::filesystem;

// Part of every cache file's name: a changed encoder changes it, and the songs are encoded again
const unsigned long long ENCODER_VERSION = 3 * 0xA24BAED4963EE407ull;

#ifdef MUSICCACHE_ENCODER

// ---- reading a song as 44.1 kHz stereo

// Any of the three formats, read in pieces as stereo floats at the file's own rate.
struct Source {
	drwav wav;
	drflac * flac = nullptr;
	drmp3 mp3;
	int kind = 0;   // 1 wav, 2 flac, 3 mp3
	unsigned channels = 0, rate = 0;
	std::vector<float> raw;

	bool Open(const fs::path & path) {
		std::wstring ext = path.extension().wstring();
		for (auto & c : ext) c = (wchar_t)towlower(c);
		const wchar_t * name = path.c_str();
		if (ext == L".wav" && drwav_init_file_w(&wav, name, nullptr)) {
			kind = 1; channels = wav.channels; rate = wav.sampleRate;
		} else if (ext == L".flac" && (flac = drflac_open_file_w(name, nullptr)) != nullptr) {
			kind = 2; channels = flac->channels; rate = flac->sampleRate;
		} else if (ext == L".mp3" && drmp3_init_file_w(&mp3, name, nullptr)) {
			kind = 3; channels = mp3.channels; rate = mp3.sampleRate;
		}
		return kind && channels >= 1 && rate >= 1000 && rate <= 384000;
	}
	void Close() {
		if (kind == 1) drwav_uninit(&wav);
		if (kind == 2) drflac_close(flac);
		if (kind == 3) drmp3_uninit(&mp3);
		kind = 0;
	}
	// the song's length in frames at its own rate, or 0 when the file does not say
	unsigned long long Length() {
		if (kind == 1) return wav.totalPCMFrameCount;
		if (kind == 2) return flac->totalPCMFrameCount;
		if (kind == 3) return drmp3_get_pcm_frame_count(&mp3);
		return 0;
	}
	// up to n frames as left, right pairs; the number read
	size_t Read(float * out, size_t n) {
		raw.resize(n * channels);
		size_t got = 0;
		if (kind == 1) got = (size_t)drwav_read_pcm_frames_f32(&wav, n, raw.data());
		if (kind == 2) got = (size_t)drflac_read_pcm_frames_f32(flac, n, raw.data());
		if (kind == 3) got = (size_t)drmp3_read_pcm_frames_f32(&mp3, n, raw.data());
		for (size_t i = 0; i < got; i++) {
			out[2 * i] = raw[i * channels];
			out[2 * i + 1] = channels > 1 ? raw[i * channels + 1] : raw[i * channels];
		}
		return got;
	}
};

// A windowed sinc resampler (Kaiser, 32 taps a side, a table of 512 phases, linear between them), in a stream: each
// output sample is made from the input around it. Down, the sinc's cutoff is the new Nyquist's.
const int HALF = 32, PHASES = 512;
double Bessel0(double x) {
	double sum = 1, term = 1;
	for (int k = 1; k < 40; k++) {
		term *= (x / (2 * k)) * (x / (2 * k));
		sum += term;
	}
	return sum;
}
struct Resampler {
	double step;                    // input samples per output sample
	std::vector<float> table;       // (PHASES + 1) * 2 * HALF
	std::vector<float> in;          // the input from the sample `base` on, two floats a frame
	long long base = 0, produced = 0, fed = 0;
	bool ended = false;

	void Init(unsigned rate) {
		step = rate / 44100.0;
		double cut = std::min(1.0, 44100.0 / rate) * 0.97;
		table.resize((PHASES + 1) * 2 * HALF);
		const double beta = 9.0, norm = Bessel0(beta);
		for (int p = 0; p <= PHASES; p++) {
			double frac = (double)p / PHASES;
			for (int k = 0; k < 2 * HALF; k++) {
				double x = (k - HALF + 1) - frac;   // distance of the tap from the output's position
				double w = 0;
				if (fabs(x) < HALF) {
					double r = x / HALF;
					w = Bessel0(beta * sqrt(1 - r * r)) / norm;
				}
				double s = fabs(x) < 1e-9 ? 1.0 : sin(3.14159265358979 * x * cut) / (3.14159265358979 * x);
				table[p * 2 * HALF + k] = (float)(s * w);
			}
		}
	}
	void Feed(const float * frames, size_t n) {
		in.insert(in.end(), frames, frames + 2 * n);
		fed += (long long)n;
	}
	// output samples made from what is fed; at the end the input is taken as followed by silence
	size_t Make(float * out, size_t max) {
		size_t made = 0;
		while (made < max) {
			double position = produced * step;
			long long at = (long long)floor(position);
			if (ended ? at >= fed : at + HALF >= fed) break;
			double frac = position - at;
			double scaled = frac * PHASES;
			int p = (int)scaled;
			float f = (float)(scaled - p);
			const float * a = &table[p * 2 * HALF], * b = a + 2 * HALF;
			double l = 0, r = 0;
			for (int k = 0; k < 2 * HALF; k++) {
				long long i = at + k - HALF + 1;
				if (i < 0 || i >= fed) continue;
				float w = a[k] + (b[k] - a[k]) * f;
				const float * s = &in[(size_t)(i - base) * 2];
				l += w * s[0];
				r += w * s[1];
			}
			out[2 * made] = (float)l;
			out[2 * made + 1] = (float)r;
			made++;
			produced++;
		}
		// drop the input no later output needs
		long long keep = (long long)floor(produced * step) - HALF;
		if (keep > base + 65536) {
			in.erase(in.begin(), in.begin() + (size_t)(keep - base) * 2);
			base = keep;
		}
		return made;
	}
};

// ---- encoding ADX

// CRI's predictor, from the highpass cutoff as the decoder computes it (ADX_GetCoefficient)
void Coefficients(int cutoff, int rate, int * c1, int * c2) {
	double a = sqrt(2.0);
	double b = a - cos(cutoff * 6.28318530717958 / rate);
	double c = a - 1.0;
	double d = (b - sqrt((b + c) * (b - c))) / c;
	*c1 = (short)(d * 8192.0);
	*c2 = (short)(d * d * -4096.0);
}

struct Encoder {
	FILE * file = nullptr;
	int c1, c2;
	int h0[2] = {}, h1[2] = {};   // each channel's last two samples as the decoder has them
	float pending[2][32];
	int pendingCount = 0;
	long long total = 0;

	// 32 samples of one channel, as 18 bytes
	void Block(int ch, const float * x, unsigned char * out) {
		int sample[32];
		for (int i = 0; i < 32; i++) {
			float v = x[i] * 32768.0f;
			sample[i] = v >= 32767 ? 32767 : v <= -32768 ? -32768 : (int)floorf(v + 0.5f);
		}
		// the scale: from the residuals against the samples themselves gives where nothing clips; the noise is the square of
		// the step, so a smaller step that clips a peak or two, or a larger one, can leave less error in all. Each of a few
		// scales around it is run closed loop and the one with the least squared error against the samples is kept.
		int a0 = h0[ch], a1 = h1[ch], maxres = 0;
		for (int i = 0; i < 32; i++) {
			int pred = (c1 * a0 + c2 * a1) >> 12;
			maxres = std::max(maxres, abs(sample[i] - pred));
			a1 = a0;
			a0 = sample[i];
		}
		const int base = std::max(1, (maxres + 6) / 7);
		static const float FACTORS[] = { 0.75f, 0.87f, 1.0f, 1.15f, 1.35f };
		int scale = base, q[32], r0 = 0, r1 = 0;
		long long least = -1;
		int last = 0;
		for (float factor : FACTORS) {
			int s = std::min(8192, std::max(1, (int)(base * factor + 0.5f)));
			if (s == last) continue;
			last = s;
			int t[32], e0 = h0[ch], e1 = h1[ch];
			long long error = 0;
			for (int i = 0; i < 32; i++) {
				int pred = (c1 * e0 + c2 * e1) >> 12;
				int n = std::clamp((int)floorf((float)(sample[i] - pred) / s + 0.5f), -8, 7);
				t[i] = n;
				int v = std::clamp(pred + n * s, -32768, 32767);
				error += (long long)(v - sample[i]) * (v - sample[i]);
				e1 = e0;
				e0 = v;
			}
			if (least < 0 || error < least) {
				least = error;
				scale = s;
				memcpy(q, t, sizeof q);
				r0 = e0;
				r1 = e1;
			}
		}
		h0[ch] = r0;
		h1[ch] = r1;
		out[0] = (unsigned char)((scale - 1) >> 8);
		out[1] = (unsigned char)(scale - 1);
		for (int i = 0; i < 16; i++) out[2 + i] = (unsigned char)(((q[2 * i] & 15) << 4) | (q[2 * i + 1] & 15));
	}
	void Flush() {
		for (int i = pendingCount; i < 32; i++) pending[0][i] = pending[1][i] = 0;
		unsigned char out[36];
		Block(0, pending[0], out);
		Block(1, pending[1], out + 18);
		fwrite(out, 1, 36, file);
		pendingCount = 0;
	}
	void Add(const float * frames, size_t n) {
		for (size_t i = 0; i < n; i++) {
			pending[0][pendingCount] = frames[2 * i];
			pending[1][pendingCount] = frames[2 * i + 1];
			total++;
			if (++pendingCount == 32) Flush();
		}
	}
	void Header() {
		unsigned char h[0x24] = { 0x80, 0, 0, 0x20, 3, 18, 4, 2, 0, 0, 0xAC, 0x44 };
		h[12] = (unsigned char)(total >> 24); h[13] = (unsigned char)(total >> 16); h[14] = (unsigned char)(total >> 8); h[15] = (unsigned char)total;
		h[16] = 0x01; h[17] = 0xF4;   // the highpass, 500 Hz
		h[18] = 3;                    // version 3, no loop
		memcpy(h + 0x1E, "(c)CRI", 6);
		fwrite(h, 1, sizeof h, file);
	}
};

// Writes the ADX of a source to dest; false when it can't be read or is empty. Progress, when given, is added the
// source's frames as they are read.
bool Encode(const fs::path & path, const fs::path & dest, std::atomic<long long> * progress = nullptr) {
	Source source;
	if (!source.Open(path)) return false;
	Resampler resampler;
	bool resample = source.rate != 44100;
	if (resample) resampler.Init(source.rate);
	Encoder enc;
	Coefficients(500, 44100, &enc.c1, &enc.c2);
	enc.file = _wfopen(dest.c_str(), L"wb");
	if (!enc.file) {
		source.Close();
		return false;
	}
	enc.Header();
	const size_t CHUNK = 16384;
	std::vector<float> frames(CHUNK * 2), made(CHUNK * 4 + 16384);
	for (;;) {
		size_t got = source.Read(frames.data(), CHUNK);
		if (got == 0) break;
		if (progress) *progress += (long long)got;
		if (!resample) {
			enc.Add(frames.data(), got);
			continue;
		}
		resampler.Feed(frames.data(), got);
		for (size_t n; (n = resampler.Make(made.data(), made.size() / 2)) > 0;) enc.Add(made.data(), n);
	}
	if (resample) {
		resampler.ended = true;
		for (size_t n; (n = resampler.Make(made.data(), made.size() / 2)) > 0;) enc.Add(made.data(), n);
	}
	source.Close();
	long long total = enc.total;
	if (enc.pendingCount) enc.Flush();
	unsigned char footer[18] = { 0x80, 0x01, 0x00, 0x0E };
	fwrite(footer, 1, sizeof footer, enc.file);
	// the sample count, now known
	enc.total = total;
	fseek(enc.file, 0, SEEK_SET);
	enc.Header();
	fclose(enc.file);
	if (total < 44100 / 4) {   // less than a quarter of a second is not a song
		_wunlink(dest.c_str());
		return false;
	}
	return true;
}

#endif  // MUSICCACHE_ENCODER

std::string Title(const fs::path & path) {
	std::wstring name = path.stem().wstring();
	std::string title;
	for (wchar_t c : name) title += (c >= 32 && c < 127 && c != '$') ? (char)c : '?';
	return title.substr(0, 120);
}

unsigned long long Hash(const std::wstring & s) {
	unsigned long long h = 1469598103934665603ull;
	for (wchar_t c : s) {
		h ^= (unsigned long long)c;
		h *= 1099511628211ull;
	}
	return h;
}

// A path as the cache's names take it: letters in lower case, as Windows' paths are the same in either
std::wstring Lower(std::wstring s) {
	for (auto & c : s) c = (wchar_t)towlower(c);
	return s;
}

// custom/music in the folder given (the executable's); JSRF_CUSTOM names another custom folder (a test's own songs)
fs::path Folder(const fs::path & beside) {
	wchar_t own[MAX_PATH];
	if (GetEnvironmentVariableW(L"JSRF_CUSTOM", own, MAX_PATH)) return fs::path(own) / L"music";
	return beside / L"custom" / L"music";
}

struct SongFile {
	fs::path source, adx;   // the song, and its file in the cache
	std::string title;      // the song's name without its extension
};

// The songs in a custom music folder, in order, each with its cache file's path. Listed is false when the folder could
// not be read whole.
std::vector<SongFile> List(const fs::path & folder, bool * listed) {
	std::vector<SongFile> songs;
	std::error_code ec;
	*listed = false;
	if (!fs::is_directory(folder, ec)) return songs;
	std::vector<fs::path> files;
	for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
		if (it->is_directory(ec)) {
			if (it->path().filename() == L".cache") it.disable_recursion_pending();
			continue;
		}
		std::wstring ext = it->path().extension().wstring();
		for (auto & c : ext) c = (wchar_t)towlower(c);
		if (ext == L".mp3" || ext == L".flac" || ext == L".wav") files.push_back(it->path());
	}
	*listed = !ec;
	std::sort(files.begin(), files.end());
	fs::path cache = folder / L".cache";
	for (const fs::path & path : files) {
		std::error_code e;
		auto size = fs::file_size(path, e);
		auto time = fs::last_write_time(path, e).time_since_epoch().count();
		wchar_t key[64];
		swprintf(key, 64, L"%016llx.adx", ENCODER_VERSION ^ Hash(Lower(path.wstring())) ^ ((unsigned long long)size * 0x9E3779B97F4A7C15ull) ^ ((unsigned long long)time * 0xC2B2AE3D27D4EB4Full));
		songs.push_back({ path, cache / key, Title(path) });
	}
	return songs;
}

// Whether a song's cache file is there
bool Ready(const SongFile & song) {
	std::error_code e;
	return fs::exists(song.adx, e);
}

#ifdef MUSICCACHE_ENCODER
// Encodes a song into the cache: into a temporary file of this process's own, then put in place, so two launchers open
// at once do not write into one file.
bool Prepare(const SongFile & song, std::atomic<long long> * progress = nullptr) {
	std::error_code e;
	fs::create_directories(song.adx.parent_path(), e);
	SetFileAttributesW(song.adx.parent_path().c_str(), FILE_ATTRIBUTE_HIDDEN);
	fs::path temp = song.adx;
	temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
	if (!Encode(song.source, temp, progress)) {
		fs::remove(temp, e);
		return false;
	}
	fs::rename(temp, song.adx, e);
	if (e) fs::remove(temp, e);   // another launcher's file got there first (and may be playing)
	return true;
}

// A song's length in frames at its own rate, for a progress bar (0 when it can't be read)
unsigned long long Length(const SongFile & song) {
	Source source;
	if (!source.Open(song.source)) return 0;
	unsigned long long n = source.Length();
	source.Close();
	return n;
}

// Removes from the cache what no song in the list has: songs gone or changed, or encoded by an older encoder. A
// temporary file is a song another launcher is encoding, or one left when a launcher was closed: only one a day old
// goes. Nothing goes when the folder could not be listed whole, since which songs are there is not known.
void Clean(const fs::path & folder, const std::vector<SongFile> & songs, bool listed) {
	if (!listed) return;
	std::error_code ec;
	auto now = fs::file_time_type::clock::now();
	for (fs::directory_iterator it(folder / L".cache", ec), end; !ec && it != end; it.increment(ec)) {
		std::error_code e;
		bool kept = false;
		for (const SongFile & song : songs) kept = kept || song.adx.filename() == it->path().filename();
		if (kept) continue;
		std::wstring name = it->path().filename().wstring();
		if (name.size() > 4 && name.compare(name.size() - 4, 4, L".tmp") == 0) {
			auto written = fs::last_write_time(it->path(), e);
			if (e || now - written < std::chrono::hours(24)) continue;
		}
		fs::remove(it->path(), e);
	}
}

#endif  // MUSICCACHE_ENCODER

}  // namespace musiccache

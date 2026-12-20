// The custom music's cache, shared by the launcher (launch/launcher.cpp), which encodes the songs, and the game
// (host/music.cpp), which plays what is encoded: each song in mods/music (.mp3, .flac, .wav, in folders too) is
// decoded, brought to 44.1 kHz stereo and written as a 16-bit WAV into mods/music/.cache, which the game's ADX
// player plays as it does its ADX songs (CRI's library reads WAV: ADXB_DecodeHeaderWav, src/CRI/adx_bwav.c). Not ADX:
// its 4-bit ADPCM, at the level of a modern master with a strong low end, leaves a buzz of noise under the bass hardly
// below the music's treble. A cache file's name is a hash of the song's path, size and time and of the encoder's version, so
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
const unsigned long long ENCODER_VERSION = 5 * 0xA24BAED4963EE407ull;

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
#ifdef _WIN32
		const wchar_t * name = path.c_str();
#define MUSICCACHE_OPEN(f) f##_w
#else   // (the other systems' paths are UTF-8 already: the _w functions would take the C locale's)
		std::string utf8 = path.string();
		const char * name = utf8.c_str();
#define MUSICCACHE_OPEN(f) f
#endif
		if (ext == L".wav" && MUSICCACHE_OPEN(drwav_init_file)(&wav, name, nullptr)) {
			kind = 1; channels = wav.channels; rate = wav.sampleRate;
		} else if (ext == L".flac" && (flac = MUSICCACHE_OPEN(drflac_open_file)(name, nullptr)) != nullptr) {
			kind = 2; channels = flac->channels; rate = flac->sampleRate;
		} else if (ext == L".mp3" && MUSICCACHE_OPEN(drmp3_init_file)(&mp3, name, nullptr)) {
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
				double s = fabs(x) < 1e-9 ? cut : sin(3.14159265358979 * x * cut) / (3.14159265358979 * x);
				table[p * 2 * HALF + k] = (float)(s * w);
			}
			// each phase passes a constant as it is: a phase that summed to more than one made the output louder by
			// where it fell between the input's samples
			double sum = 0;
			for (int k = 0; k < 2 * HALF; k++) sum += table[p * 2 * HALF + k];
			for (int k = 0; k < 2 * HALF; k++) table[p * 2 * HALF + k] = (float)(table[p * 2 * HALF + k] / sum);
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

// ---- writing the WAV

// 16-bit stereo PCM at 44.1 kHz, from floats, with triangular dither (a source of more bits keeps its quiet detail as
// noise rather than as distortion); the dither's generator is fixed, so a song's file is the same every time
struct Writer {
	static constexpr float CEILING = 32766.0f / 32768.0f;   // the highest peak, with room for the dither
	FILE * file = nullptr;
	long long total = 0;
	float gain = 1.0f;
	unsigned int seed = 0x9E3779B9u;
	std::vector<short> out;

	float Random() {
		seed = seed * 1664525u + 1013904223u;
		return (float)(seed >> 8) / 16777216.0f;
	}
	void Add(const float * frames, size_t n) {
		out.resize(n * 2);
		for (size_t i = 0; i < n * 2; i++) {
			float v = frames[i] * gain * 32768.0f + (Random() - Random());
			out[i] = (short)(v >= 32767.0f ? 32767 : v <= -32768.0f ? -32768 : (int)floorf(v + 0.5f));
		}
		fwrite(out.data(), sizeof(short), n * 2, file);
		total += (long long)n;
	}
	void Header() {
		unsigned int bytes = (unsigned int)(total * 4);
		unsigned char h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0,
		                        1, 0, 2, 0, 0x44, 0xAC, 0, 0, 0x10, 0xB1, 2, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a' };
		unsigned int riff = bytes + 36;
		memcpy(h + 4, &riff, 4);
		memcpy(h + 40, &bytes, 4);
		fwrite(h, 1, sizeof h, file);
	}
};

// Writes the WAV of a source to dest; false when it can't be read or is empty. Progress, when given, is added the
// source's frames as they are read.
bool Encode(const fs::path & path, const fs::path & dest, std::atomic<long long> * progress = nullptr) {
	// The song is read twice: first for its highest peak at 44.1 kHz, then written turned down by as much as keeps that
	// peak within 16 bits. A master at full scale has peaks between its samples that a change of rate brings out, a
	// percent or two over; cut off, they buzz along with the bass.
	float peak = 0;
	long long total = 0;
	FILE * file = nullptr;
	Writer enc;
	for (int pass = 0; pass < 2; pass++) {
		Source source;
		if (!source.Open(path)) return false;
		Resampler resampler;
		bool resample = source.rate != 44100;
		if (resample) resampler.Init(source.rate);
		if (pass == 1) {
			file = enc.file = _wfopen(dest.wstring().c_str(), L"wb");
			if (!file) {
				source.Close();
				return false;
			}
			enc.gain = peak > enc.CEILING ? enc.CEILING / peak : 1.0f;
			enc.Header();
		}
		auto take = [&](const float * f, size_t n) {
			if (pass == 1) {
				enc.Add(f, n);
				return;
			}
			for (size_t i = 0; i < n * 2; i++) peak = std::max(peak, fabsf(f[i]));
			total += (long long)n;
		};
		const size_t CHUNK = 16384;
		std::vector<float> frames(CHUNK * 2), made(CHUNK * 4 + 16384);
		long long read = 0;
		for (;;) {
			size_t got = source.Read(frames.data(), CHUNK);
			if (got == 0) break;
			if (progress) *progress += (long long)((read + (long long)got) / 2 - read / 2) ;   // half the length a pass
			read += (long long)got;
			if (!resample) {
				take(frames.data(), got);
				continue;
			}
			resampler.Feed(frames.data(), got);
			for (size_t n; (n = resampler.Make(made.data(), made.size() / 2)) > 0;) take(made.data(), n);
		}
		if (resample) {
			resampler.ended = true;
			for (size_t n; (n = resampler.Make(made.data(), made.size() / 2)) > 0;) take(made.data(), n);
		}
		source.Close();
		if (pass == 0 && total < 44100 / 4) return false;   // less than a quarter of a second is not a song
	}
	// the length, now known
	fseek(file, 0, SEEK_SET);
	enc.Header();
	fclose(file);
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

// mods/music in the folder given (the executable's); JSRF_CUSTOM names another mods folder (a test's own songs).
// Up to 0.9.10 it was custom/music: what is there is moved, once, song by song, as an update has made mods/music by
// then.
fs::path Folder(const fs::path & beside) {
	wchar_t own[MAX_PATH];
	if (GetEnvironmentVariableW(L"JSRF_CUSTOM", own, MAX_PATH)) return fs::path(own) / L"music";
	fs::path music = beside / L"mods" / L"music", old = beside / L"custom";
	std::error_code error;
	if (fs::is_directory(old / L"music", error)) {
		fs::create_directories(music, error);
		std::vector<fs::path> entries;
		for (auto & entry : fs::directory_iterator(old / L"music", error)) entries.push_back(entry.path());
		for (auto & entry : entries)
			if (!fs::exists(music / entry.filename(), error)) fs::rename(entry, music / entry.filename(), error);
		fs::remove(old / L"music", error);   // (when nothing is left in them)
		fs::remove(old, error);
	}
	return music;
}

struct SongFile {
	fs::path source, cached;   // the song, and its file in the cache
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
		swprintf(key, 64, L"%016llx.wav", ENCODER_VERSION ^ Hash(Lower(path.wstring())) ^ ((unsigned long long)size * 0x9E3779B97F4A7C15ull) ^ ((unsigned long long)time * 0xC2B2AE3D27D4EB4Full));
		songs.push_back({ path, cache / key, Title(path) });
	}
	return songs;
}

// Whether a song's cache file is there
bool Ready(const SongFile & song) {
	std::error_code e;
	return fs::exists(song.cached, e);
}

#ifdef MUSICCACHE_ENCODER
// Encodes a song into the cache: into a temporary file of this process's own, then put in place, so two launchers open
// at once do not write into one file.
bool Prepare(const SongFile & song, std::atomic<long long> * progress = nullptr) {
	std::error_code e;
	fs::create_directories(song.cached.parent_path(), e);
	SetFileAttributesW(song.cached.parent_path().wstring().c_str(), FILE_ATTRIBUTE_HIDDEN);
	fs::path temp = song.cached;
	temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
	if (!Encode(song.source, temp, progress)) {
		fs::remove(temp, e);
		return false;
	}
	fs::rename(temp, song.cached, e);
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
		for (const SongFile & song : songs) kept = kept || song.cached.filename() == it->path().filename();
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

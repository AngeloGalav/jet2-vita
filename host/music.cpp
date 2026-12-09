// Custom music: the songs a player puts in custom/music beside the executable (.mp3, .flac, .wav, in folders too) play
// as radio songs. The game plays CRI ADX files, so a thread decodes each song, brings it to 44.1 kHz stereo and encodes it
// as ADX (the standard format of the game's own songs) into custom/music/.cache, where the next start finds it. A song is
// listed as soon as its file is done. The game asks for a song's path (D:\$custom\N.adx), and host/files.cpp opens the
// cache file of song N (HostCustomMusicFile).
#include <windows.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include "host.h"

#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_OGG
#include "dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"

extern "C" int HostCustomMusicSetting(void);   // host/window.cpp
extern "C" int HostCustomMusicCount(void);

namespace {

namespace fs = std::filesystem;

struct Song {
	std::wstring file;   // the ADX in the cache
	std::string title;   // the source's name without its extension
};
CRITICAL_SECTION s_lock;
std::vector<Song> s_songs;
bool s_started;

// custom/music beside the executable; JSRF_CUSTOM names another custom folder (a test's own songs)
fs::path MusicFolder() {
	wchar_t own[MAX_PATH];
	if (GetEnvironmentVariableW(L"JSRF_CUSTOM", own, MAX_PATH)) return fs::path(own) / L"music";
	wchar_t path[MAX_PATH];
	GetModuleFileNameW(nullptr, path, MAX_PATH);
	return fs::path(path).parent_path() / L"custom" / L"music";
}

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

// Part of every cache file's name: a changed encoder changes it, and the songs are encoded again
const unsigned long long ENCODER_VERSION = 3 * 0xA24BAED4963EE407ull;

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

// Writes the ADX of a source to dest; false when it can't be read or is empty.
bool Encode(const fs::path & path, const fs::path & dest) {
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
		Sleep(1);   // gives the CPU up between pieces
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

unsigned __stdcall Scan(void *) {
	// background mode: the lowest CPU priority and also the lowest I/O and memory priority, so the encoding of songs while
	// the game plays never competes with its streams or its audio
	SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
	fs::path folder = MusicFolder();
	std::error_code ec;
	if (!fs::is_directory(folder, ec)) return 0;
	fs::path cache = folder / L".cache";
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
	std::sort(files.begin(), files.end());
	fs::create_directories(cache, ec);
	SetFileAttributesW(cache.c_str(), FILE_ATTRIBUTE_HIDDEN);
	std::vector<std::wstring> keep;
	int skipped = 0;
	for (const fs::path & path : files) {
		std::error_code e;
		auto size = fs::file_size(path, e);
		auto time = fs::last_write_time(path, e).time_since_epoch().count();
		wchar_t key[64];
		swprintf(key, 64, L"%016llx.adx", ENCODER_VERSION ^ Hash(path.wstring()) ^ ((unsigned long long)size * 0x9E3779B97F4A7C15ull) ^ ((unsigned long long)time * 0xC2B2AE3D27D4EB4Full));
		fs::path adx = cache / key;
		keep.push_back(key);
		if (!fs::exists(adx, e)) {
			fs::path temp = adx;
			temp += L".tmp";
			double start = GetTickCount64() / 1000.0;
			if (!Encode(path, temp)) {
				HostLog("custom music: %s can't be used, skipped", path.u8string().c_str());
				fs::remove(temp, e);
				skipped++;
				continue;
			}
			fs::rename(temp, adx, e);
			HostLog("custom music: %s encoded (%.1f s)", path.u8string().c_str(), GetTickCount64() / 1000.0 - start);
		}
		EnterCriticalSection(&s_lock);
		s_songs.push_back({ adx.wstring(), Title(path) });
		LeaveCriticalSection(&s_lock);
	}
	// what is left in the cache of songs that are gone or changed
	for (fs::directory_iterator it(cache, ec), end; !ec && it != end; it.increment(ec)) {
		if (std::find(keep.begin(), keep.end(), it->path().filename().wstring()) == keep.end()) fs::remove(it->path(), ec);
	}
	HostLog("custom music: %d songs ready%s", (int)s_songs.size(), skipped ? ", some skipped" : "");
	return 0;
}

void Start() {
	if (s_started) return;
	s_started = true;
	InitializeCriticalSection(&s_lock);
	HANDLE thread = (HANDLE)_beginthreadex(nullptr, 0, Scan, nullptr, 0, nullptr);
	if (thread) {
		SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
		CloseHandle(thread);
	}
}

}  // namespace

// Starts the scan at boot when the setting is on (host/window.cpp), so the songs are ready by the first radio song
void HostCustomMusicStart() {
	Start();
}

// The cache file of song n, for host/files.cpp; empty when there is none
std::wstring HostCustomMusicFile(int n) {
	if (!s_started) return L"";
	EnterCriticalSection(&s_lock);
	std::wstring file = n >= 0 && n < (int)s_songs.size() ? s_songs[n].file : L"";
	LeaveCriticalSection(&s_lock);
	return file;
}

extern "C" {

// The setting: 0 off, 1 mixed, 2 only; 0 too while no song is ready. Starts the scan once the setting is on.
int HostCustomMusicMode(void) {
	int mode = HostCustomMusicSetting();
	if (!mode) return 0;
	Start();
	return HostCustomMusicCount() > 0 ? mode : 0;
}

int HostCustomMusicCount(void) {
	if (!s_started) return 0;
	EnterCriticalSection(&s_lock);
	int n = (int)s_songs.size();
	LeaveCriticalSection(&s_lock);
	return n;
}

// The game's path of song n, "D:\$custom\N.adx"; 0 when there is no such song
int HostCustomMusicPath(int n, char * path, int size) {
	if (n < 0 || n >= HostCustomMusicCount()) return 0;
	snprintf(path, size, "D:\\$custom\\%d.adx", n);
	return 1;
}

// The title of song n, its file's name: for the garage's list
int HostCustomMusicTitle(int n, char * title, int size) {
	if (n < 0 || n >= HostCustomMusicCount()) return 0;
	EnterCriticalSection(&s_lock);
	snprintf(title, size, "%s", s_songs[n].title.c_str());
	LeaveCriticalSection(&s_lock);
	return 1;
}

}

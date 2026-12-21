// Custom music: the songs a player puts in mods/music beside the executable (.mp3, .flac, .wav, in folders too) play
// as radio songs. The launcher writes each as a WAV, which the game's CRI player plays as it does an ADX, into
// mods/music/.cache (host/musiccache.h) before the game starts. The game plays the songs that are encoded and nothing else: a song the
// launcher has not encoded (the game started without it) is not listed. The game asks for a song's path
// (D:\$custom\N.adx), and host/files.cpp opens the cache file of song N (HostCustomMusicFile).
#include <windows.h>
#include "host.h"
#include "musiccache.h"
#include "native.h"

extern "C" int HostCustomMusicSetting(void);   // host/window.cpp
extern "C" int HostCustomMusicCount(void);

namespace {

namespace fs = std::filesystem;

struct Song {
	std::wstring file;   // the WAV in the cache
	std::string title;   // the source's name without its extension
};
std::vector<Song> s_songs;
bool s_started;

// A test's songs (JSRF_TEST_MUSIC="COUNT,SECONDS", tools/flows/music-*.flow): so many tones that long, each a pitch of
// its own, written as the cache's files are into test-music where the game was started, in place of mods/music
bool TestSongs() {
	const char * test = getenv("JSRF_TEST_MUSIC");
	if (!test) return false;
	int count = 4, seconds = 8;
	sscanf(test, "%d,%d", &count, &seconds);
	std::error_code e;
	fs::create_directories("test-music", e);
	for (int n = 0; n < count; n++) {
		fs::path file = fs::absolute(fs::path("test-music") / (std::to_string(n) + ".wav"), e);
		FILE * out = _wfopen(file.wstring().c_str(), L"wb");
		if (!out) continue;
		unsigned frames = 44100u * seconds, bytes = frames * 4;
		struct { char riff[4]; unsigned size; char wave[8]; unsigned fmtSize; unsigned short format, channels; unsigned rate, byteRate; unsigned short align, bits; char data[4]; unsigned dataSize; } header = {
			{ 'R', 'I', 'F', 'F' }, 36 + bytes, { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' }, 16, 1, 2, 44100, 44100 * 4, 4, 16, { 'd', 'a', 't', 'a' }, bytes };
		fwrite(&header, sizeof header, 1, out);
		std::vector<short> samples(frames * 2);
		for (unsigned i = 0; i < frames; i++)
			samples[i * 2] = samples[i * 2 + 1] = (short)(3000 * sin(6.2831853 * (220 + 110 * n) * i / 44100));
		fwrite(samples.data(), 2, samples.size(), out);
		fclose(out);
		s_songs.push_back({ file.wstring(), "Test " + std::to_string(n) });
	}
	HostLog("custom music: %d test songs of %d seconds", (int)s_songs.size(), seconds);
	return true;
}

// The songs whose cache file is there, listed once
void Start() {
	if (s_started) return;
	s_started = true;
	if (TestSongs()) return;
	wchar_t exe[MAX_PATH];
	GetModuleFileNameW(nullptr, exe, MAX_PATH);
	std::string native = HostNativePath(exe);   // (the same path as the launcher's: a cache file is named by it)
	bool listed;
	int missing = 0;
	for (const musiccache::SongFile & song : musiccache::List(musiccache::Folder(fs::path(std::u8string(native.begin(), native.end())).parent_path()), &listed)) {
		if (musiccache::Ready(song)) s_songs.push_back({ song.cached.wstring(), song.title });
		else missing++;
	}
	HostLog("custom music: %d songs ready%s", (int)s_songs.size(), missing ? ", some not encoded (the launcher encodes them)" : "");
}

}  // namespace

// Lists the songs at boot when the setting is on (host/window.cpp)
void HostCustomMusicStart() {
	Start();
}

// The cache file of song n, for host/files.cpp; empty when there is none
std::wstring HostCustomMusicFile(int n) {
	if (!s_started) return L"";
	return n >= 0 && n < (int)s_songs.size() ? s_songs[n].file : L"";
}

extern "C" {

// The setting: 0 off, 1 mixed, 2 only. Mixed with no song encoded is 0, the game's music; Only stays Only, and with no
// song the radio plays nothing. Lists the songs once the setting is on.
int HostCustomMusicMode(void) {
	int mode = HostCustomMusicSetting();
	if (!mode) return 0;
	Start();
	return mode == 2 || HostCustomMusicCount() > 0 ? mode : 0;
}

int HostCustomMusicCount(void) {
	return s_started ? (int)s_songs.size() : 0;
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
	snprintf(title, size, "%s", s_songs[n].title.c_str());
	return 1;
}

}

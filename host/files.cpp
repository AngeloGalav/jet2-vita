// The game's paths on the host: D: is the disc's files, U: (and T:) the save folder beside the executable, Z: the cache
// folder beside it. save has the game's save, JSRFDATA.SAV; a graffiti the player drew and saved is a folder of mods\\graffiti.
#include <windows.h>
#include <ctype.h>
#include <wctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include "host.h"
#include "net.h"
extern "C" void HostNetCancel(void);   // host/online.cpp: leaves the online world

static std::wstring Widen(const char * s) {
	std::wstring w;
	for (; *s; s++) w += (wchar_t)(unsigned char)*s;
	return w;
}

static std::wstring ExecutableFolder() {
	wchar_t path[MAX_PATH];
	GetModuleFileNameW(nullptr, path, MAX_PATH);
	std::wstring s = path;
	return s.substr(0, s.find_last_of(L'\\') + 1);
}

// The folder with default.xbe and Media: JSRF_DATA, else the game folder the launcher unpacks the disc into, else the
// executable's own folder.
static const std::wstring & DataFolder() {
	static std::wstring folder = [] {
		wchar_t value[MAX_PATH];
		if (GetEnvironmentVariableW(L"JSRF_DATA", value, MAX_PATH)) return std::wstring(value) + L"\\";
		std::wstring game = ExecutableFolder() + L"game\\";
		if (GetFileAttributesW((game + L"Media").c_str()) != INVALID_FILE_ATTRIBUTES) return game;
		return ExecutableFolder();
	}();
	return folder;
}

// for what looks for a file of the disc itself (host/net.cpp, host/online.cpp)
std::wstring HostDataFolder() { return DataFolder(); }
void HostSyncGate();   // host/sync.cpp

std::wstring HostCustomMusicFile(int n);   // host/music.cpp

// Italian is played as the game's fifth language, Spanish (host/window.cpp HostLanguage): the game asks for Spanish's
// files and is given Italian's, which a European disc has beside them. A file is known by its path after the drive,
// whichever the drive: the game's cache on Z: keeps a file of the disc by the same path.
extern "C" int HostLanguageChosen(void);   // host/window.cpp
static std::string ItalianFile(const char * rest) {
	static const char * const files[][2] = {
		{ "Media\\Mark\\List_spa.bin", "Media\\Mark\\List_ita.bin" }, { "Media\\Mark\\List_spa.dat", "Media\\Mark\\List_ita.dat" },
		{ "Media\\Mark\\tex_spa.dat", "Media\\Mark\\tex_ita.dat" }, { "Media\\Ending\\tex_Spa.dat", "Media\\Ending\\tex_Ita.dat" },
		{ "Media\\Disp\\SprNorm4.bin", "Media\\Disp\\SprNorm5.bin" }, { "Media\\Disp\\SprNorm4.dat", "Media\\Disp\\SprNorm5.dat" },
		{ "Media\\Garage\\Garage40.bin", "Media\\Garage\\Garage50.bin" }, { "Media\\Garage\\Garage40.dat", "Media\\Garage\\Garage50.dat" },
		{ "Media\\Garage\\Garage41.bin", "Media\\Garage\\Garage51.bin" }, { "Media\\Garage\\Garage41.dat", "Media\\Garage\\Garage51.dat" },
		{ "Media\\Title\\TitleS.bin", "Media\\Title\\TitleI.bin" }, { "Media\\Title\\TitleS.dat", "Media\\Title\\TitleI.dat" },
		{ "Media\\Title\\LogoS.dat", "Media\\Title\\LogoI.dat" },
	};
	if (HostLanguageChosen() == 5)
		for (const auto & file : files)
			if (!_stricmp(rest, file[0])) return file[1];
	return rest;
}

// The save folder: JSRF_SAVE, a test's own (tools/test.py, tools/flow.py), else save beside the executable.
static const std::wstring & SaveFolder() {
	static std::wstring folder = [] {
		const char * own = getenv("JSRF_SAVE");
		std::wstring base = own ? Widen(own) : ExecutableFolder() + L"save";
		CreateDirectoryW(base.c_str(), nullptr);
		return base + L"\\";
	}();
	return folder;
}

// for the story's save as the server keeps it (host/sync.cpp)
std::wstring HostSaveFolder() { return SaveFolder(); }

// The game's cache of the disc's files, which it makes again when it is not there: cache beside the executable (in a
// test's save folder when it has its own). Up to 0.9.10 it was save\Z, which is moved, so save has only saves.
static const std::wstring & CacheFolder();
// Other players' models, downloaded (host/skins.cpp)
std::wstring HostNetFolder() {
	static std::wstring folder = [] {
		std::wstring f = CacheFolder() + L"net\\";
		CreateDirectoryW(f.c_str(), nullptr);
		return f;
	}();
	return folder;
}

static const std::wstring & CacheFolder() {
	static std::wstring folder = [] {
		std::wstring base = getenv("JSRF_SAVE") ? SaveFolder() + L"cache" : ExecutableFolder() + L"cache";
		std::wstring old = SaveFolder() + L"Z";
		if (GetFileAttributesW(old.c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW(base.c_str()) == INVALID_FILE_ATTRIBUTES)
			MoveFileExW(old.c_str(), base.c_str(), 0);
		CreateDirectoryW(base.c_str(), nullptr);
		return base + L"\\";
	}();
	return folder;
}

// The graffiti the player drew and saved, a folder each: mods\graffiti beside the executable, where the songs are
// (mods\music, host/music.cpp); in a test's own save folder when it has one. The game has them as U:\$graffiti\.
static const std::wstring & GraffitiFolder() {
	static std::wstring folder = [] {
		std::wstring base = ExecutableFolder() + L"mods";
		if (getenv("JSRF_SAVE")) base = SaveFolder() + L"graffiti";
		else {
			CreateDirectoryW(base.c_str(), nullptr);
			base += L"\\graffiti";
		}
		CreateDirectoryW(base.c_str(), nullptr);
		return base + L"\\";
	}();
	return folder;
}

std::wstring HostGraffitiFolder() { return GraffitiFolder(); }   // host/textures.cpp: the pictures put there

static const std::map<std::wstring, std::wstring> & ModFiles();
static std::wstring Translate(const char * name) {
	static bool ready = (ModFiles(), true);   // clear modded files from the cache before anything is read
	(void)ready;
	if (!_strnicmp(name, "U:\\$graffiti\\", 13)) return GraffitiFolder() + Widen(name + 13);
	// port: a custom song, D:\$custom\N.adx, is the cache file of song N (host/music.cpp)
	if (!_strnicmp(name, "D:\\$custom\\", 11)) return HostCustomMusicFile(atoi(name + 11));
	// another player's model (host/skins.cpp): D:\$net\<k>\<Name>.dat, and the disc's own file where it sent none
	if (!_strnicmp(name, "D:\\$net\\", 8)) {
		const char * rest = name + 8, * slash = strchr(rest, '\\');
		unsigned k = (unsigned)atoi(rest);
		if (!slash || !k || k > 255 || strchr(slash + 1, '\\') || strstr(slash + 1, "..")) return L"";
		size_t length = strlen(slash + 1);
		bool bin = length > 4 && !_stricmp(slash + 1 + length - 4, ".bin");
		std::wstring file = HostNetFolder() + std::to_wstring(k) + (bin ? L"\\model.bin" : L"\\model.dat");
		if (GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES) return file;
		return DataFolder() + L"Media\\Player\\" + Widen(slash + 1);
	}
	if (name[0] && name[1] == ':') {
		char drive = (char)toupper(name[0]);
		std::wstring base;
		if (drive == 'D') {
			base = DataFolder();
		} else if (drive == 'T' || drive == 'U') {
			base = SaveFolder();
		} else if (drive == 'Z') {
			base = CacheFolder();
		} else {
			return Widen(name);
		}
		const char * rest = name + 2;
		while (*rest == '\\' || *rest == '/') rest++;
		return base + Widen(ItalianFile(rest).c_str());
	}
	return Widen(name);
}

// ---- mods: files that replace the disc's ----
// Any file under mods (except music, graffiti, skins) replaces the disc file with the same name, e.g.
// mods\characters\Cool Beat\Beat.dat. Names the disc has in several folders need the path from Media on.
// The cache (Z:) keeps copies of disc files, so at startup we delete the cached copies of modded files, and of files
// modded last time (cache\mods.txt) so removing a mod works.
static std::wstring Lower(std::wstring s) {
	for (wchar_t & c : s) c = (wchar_t)towlower(c);
	return s;
}

static void ListFiles(const std::wstring & folder, const std::wstring & under, std::vector<std::wstring> & out, int depth = 0) {
	if (depth > 8) return;
	WIN32_FIND_DATAW found;
	HANDLE find = FindFirstFileW((folder + L"*").c_str(), &found);
	if (find == INVALID_HANDLE_VALUE) return;
	do {
		std::wstring name = found.cFileName;
		if (name == L"." || name == L".." || name[0] == L'.') continue;
		if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ListFiles(folder + name + L"\\", under + name + L"\\", out, depth + 1);
		else out.push_back(under + name);
	} while (FindNextFileW(find, &found));
	FindClose(find);
}

// A test's mods are in its save folder
static const std::wstring & ModsFolder() {
	static std::wstring folder = getenv("JSRF_SAVE") ? SaveFolder() + L"mods\\" : ExecutableFolder() + L"mods\\";
	return folder;
}
std::wstring HostModsFolder() { return ModsFolder(); }   // (host/skins.cpp)

// Lower-case disc path (media\...) -> mod file
static const std::map<std::wstring, std::wstring> & ModFiles() {
	static std::map<std::wstring, std::wstring> found = [] {
		std::map<std::wstring, std::wstring> map;
		std::vector<std::wstring> disc, mods;
		ListFiles(DataFolder() + L"Media\\", L"media\\", disc);
		// every tail of every disc path (beat.dat, player\beat.dat, media\player\beat.dat); empty if not unique
		std::map<std::wstring, std::wstring> tails, names;
		auto add = [](std::map<std::wstring, std::wstring> & to, const std::wstring & key, const std::wstring & path) {
			auto it = to.find(key);
			if (it == to.end()) to[key] = path;
			else if (it->second != path) it->second.clear();
		};
		for (const std::wstring & path : disc) {
			std::wstring lower = Lower(path);
			for (size_t at = 0; at != std::wstring::npos; at = lower.find(L'\\', at + 1)) add(tails, lower.substr(at ? at + 1 : 0), lower);
			add(names, lower.substr(lower.find_last_of(L'\\') + 1), lower);
		}
		std::vector<std::pair<std::wstring, std::wstring>> lost;   // disc path, mod file that lost it
		ListFiles(ModsFolder(), L"", mods);
		std::sort(mods.begin(), mods.end());
		for (const std::wstring & rel : mods) {
			std::wstring lower = Lower(rel), top = lower.substr(0, lower.find(L'\\'));
			if (top == L"music" || top == L"graffiti" || top == L"skins" || lower.find(L"__macosx") != std::wstring::npos) continue;
			// the longest tail of the mod's path the disc has, so Media\Sounds\pv_rapid.dat still finds Sounds\SE's
			std::wstring disc;
			for (size_t at = 0; at != std::wstring::npos; at = lower.find(L'\\', at + 1)) {
				auto it = tails.find(lower.substr(at ? at + 1 : 0));
				if (it != tails.end()) { disc = it->second; break; }
			}
			// a renamed file (GOTHBis.dat, VENOMpv_p_jam.dat): the longest disc name it ends with
			std::wstring name = lower.substr(lower.find_last_of(L'\\') + 1);
			for (size_t at = 1; disc.empty() && at + 7 <= name.size(); at++) {
				auto it = names.find(name.substr(at));
				if (it != names.end()) disc = it->second;
			}
			if (disc.empty()) continue;
			if (map.count(disc)) {
				HostLog("mods: %ls is left out: %ls has that file already", rel.c_str(), map[disc].c_str());
				lost.push_back({ disc, rel });
				continue;
			}
			map[disc] = rel;
			HostLog("mods: %ls in place of the disc's %ls", rel.c_str(), disc.c_str());
		}
		// a model's .dat and .bin go together: when one of a mod's lost to another mod, its other half is left out too
		auto folder = [](const std::wstring & path) { return path.substr(0, path.find_last_of(L'\\') + 1); };
		for (auto & l : lost) {
			std::wstring other = l.first, ext = other.substr(other.size() - 4);
			if (ext != L".dat" && ext != L".bin") continue;
			other.replace(other.size() - 4, 4, ext == L".dat" ? L".bin" : L".dat");
			auto it = map.find(other);
			if (it == map.end() || folder(it->second) != folder(l.second)) continue;
			HostLog("mods: %ls is left out too", it->second.c_str());
			map.erase(it);
		}
		for (auto & m : map) m.second = ModsFolder() + m.second;
		std::wstring record = CacheFolder() + L"mods.txt";
		std::set<std::wstring> clear;
		if (FILE * file = _wfopen(record.c_str(), L"r")) {
			char line[1024];
			while (fgets(line, sizeof line, file)) {
				line[strcspn(line, "\r\n")] = 0;
				if (*line) clear.insert(Widen(line));
			}
			fclose(file);
		}
		for (auto & m : map) clear.insert(m.first);
		for (const std::wstring & path : clear)
			if (path.find(L"..") == std::wstring::npos) DeleteFileW((CacheFolder() + path).c_str());
		if (map.empty()) DeleteFileW(record.c_str());
		else if (FILE * file = _wfopen(record.c_str(), L"w")) {
			for (auto & m : map) {
				std::string narrow(m.first.begin(), m.first.end());
				fprintf(file, "%s\n", narrow.c_str());
			}
			fclose(file);
		}
		return map;
	}();
	return found;
}

// The mod file for a D: path, if any
static const std::wstring * ModFile(const char * name) {
	if (!name[0] || name[1] != ':' || toupper(name[0]) != 'D') return nullptr;
	const char * rest = name + 2;
	while (*rest == '\\' || *rest == '/') rest++;
	std::wstring key = Lower(Widen(ItalianFile(rest).c_str()));
	for (wchar_t & c : key) if (c == L'/') c = L'\\';
	auto it = ModFiles().find(key);
	return it == ModFiles().end() ? nullptr : &it->second;
}

static std::wstring TranslateRead(const char * name) {
	if (_strnicmp(name, "D:\\$net\\", 8))
		if (const std::wstring * mod = ModFile(name)) return *mod;
	return Translate(name);
}

// Whether a mod replaces this disc file (host/skins.cpp)
extern "C" int HostDiscFileModded(const char * name) { return ModFile(name) != nullptr; }

// Whether a file of the disc is there (D:\Media\Mission\mssn0225.bin): for the tests' starts (host/start.cpp,
// JSRF_BLOCKING in src/JSRF/Mission/CMission.cpp), which leave out a mission the disc does not have.
extern "C" int HostDiscFileExists(const char * name) {
	return GetFileAttributesW(TranslateRead(name).c_str()) != INVALID_FILE_ATTRIBUTES;
}

static void * ReadWhole(const std::wstring & path, unsigned * size) {
	HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (file == INVALID_HANDLE_VALUE) return nullptr;
	DWORD bytes = GetFileSize(file, nullptr), done = 0;
	void * block = bytes && bytes != INVALID_FILE_SIZE ? malloc(bytes) : nullptr;
	if (block && (!ReadFile(file, block, bytes, &done, nullptr) || done != bytes)) { free(block); block = nullptr; }
	CloseHandle(file);
	if (block && size) *size = bytes;
	return block;
}

// A file of the disc, whole, in memory of malloc's (NULL when it is not there): for what the online game takes of a
// mission's file that the game itself has not loaded (Mission/NetDoors.cpp)
extern "C" void * HostDiscFileWhole(const char * name, unsigned * size) { return ReadWhole(TranslateRead(name), size); }
// The disc's own file, never a mod's
extern "C" void * HostDiscFileOriginal(const char * name, unsigned * size) { return ReadWhole(Translate(name), size); }

extern "C" void HostDiscFileFree(void * block) { free(block); }

// How long an ADX stream of the disc plays, in 60 Hz frames, from its header (0: not one, or not there): what a
// network session takes a stream's state from, in place of the stream (CTrtADXStreamManagerXbox.cpp)
extern "C" int HostStreamFrames(const char * name) {
	HANDLE file = CreateFileW(TranslateRead(name).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (file == INVALID_HANDLE_VALUE) return 0;
	unsigned char h[16] = {};
	DWORD done = 0;
	ReadFile(file, h, sizeof h, &done, nullptr);
	CloseHandle(file);
	unsigned rate = h[8] << 24 | h[9] << 16 | h[10] << 8 | h[11], samples = (unsigned)h[12] << 24 | h[13] << 16 | h[14] << 8 | h[15];
	if (done != sizeof h || h[0] != 0x80 || !rate) return 0;
	return (int)((double)samples * 60 / rate) + 1;
}

extern "C" {

HANDLE __stdcall HostCreateFile(const char * name, DWORD access, DWORD share, SECURITY_ATTRIBUTES * security,
                                DWORD disposition, DWORD flags, HANDLE model) {
	// unbuffered reads assume the sector sizes of the Xbox's drives
	flags &= ~FILE_FLAG_NO_BUFFERING;
	bool reading = !(access & GENERIC_WRITE) && disposition == OPEN_EXISTING;
	HANDLE file = CreateFileW((reading ? TranslateRead(name) : Translate(name)).c_str(), access, share | FILE_SHARE_READ, security, disposition, flags, model);
	if (getenv("JSRF_FILES")) HostLog("open %s%s", name, file == INVALID_HANDLE_VALUE ? " (missing)" : "");
	HostEvent("open %s%s", name, file == INVALID_HANDLE_VALUE ? " (missing)" : "");
	// T:, U: and Z: miss as a matter of course: the game looks in its cache on Z: before the disc, and for saves that
	// are not made yet. A miss is news only elsewhere.
	char drive = name[0] && name[1] == ':' ? (char)toupper(name[0]) : 0;
	if (file == INVALID_HANDLE_VALUE && drive != 'T' && drive != 'U' && drive != 'Z') {
		static int misses;
		if (misses++ < 40) HostLog("missing file: %s (%lu)", name, GetLastError());
	}
	return file;
}

HANDLE __stdcall HostFindFirstFile(const char * name, WIN32_FIND_DATAA * out) {
	WIN32_FIND_DATAW data;
	HANDLE find = FindFirstFileW(TranslateRead(name).c_str(), &data);
	if (find != INVALID_HANDLE_VALUE) {
		out->dwFileAttributes = data.dwFileAttributes;
		out->ftCreationTime = data.ftCreationTime;
		out->ftLastAccessTime = data.ftLastAccessTime;
		out->ftLastWriteTime = data.ftLastWriteTime;
		out->nFileSizeHigh = data.nFileSizeHigh;
		out->nFileSizeLow = data.nFileSizeLow;
		WideCharToMultiByte(CP_ACP, 0, data.cFileName, -1, out->cFileName, MAX_PATH, nullptr, nullptr);
		out->cAlternateFileName[0] = 0;
	}
	return find;
}

// The game's reads and writes that it does not wait for (FileManager asks each frame whether one is done): in a
// network session they are done when they return, so a load takes the same ticks on every machine whatever its disk.
// Only the game's own thread's: the sound's streams keep theirs.
BOOL __stdcall HostReadFile(HANDLE file, void * buffer, DWORD bytes, DWORD * done, OVERLAPPED * overlapped) {
	BOOL ok = ReadFile(file, buffer, bytes, done, overlapped);
	if (!ok && overlapped && GetLastError() == ERROR_IO_PENDING && net::Session() && net::MainThread()) {
		DWORD count;
		GetOverlappedResult(file, overlapped, &count, TRUE);
		SetLastError(ERROR_IO_PENDING);
	}
	return ok;
}

BOOL __stdcall HostWriteFile(HANDLE file, const void * buffer, DWORD bytes, DWORD * done, OVERLAPPED * overlapped) {
	BOOL ok = WriteFile(file, buffer, bytes, done, overlapped);
	if (!ok && overlapped && GetLastError() == ERROR_IO_PENDING && net::Session() && net::MainThread()) {
		DWORD count;
		GetOverlappedResult(file, overlapped, &count, TRUE);
		SetLastError(ERROR_IO_PENDING);
	}
	return ok;
}

BOOL __stdcall HostCreateDirectory(const char * name, SECURITY_ATTRIBUTES * security) {
	return CreateDirectoryW(Translate(name).c_str(), security);
}

BOOL __stdcall HostDeleteFile(const char * name) { return DeleteFileW(Translate(name).c_str()); }

BOOL __stdcall HostCopyFile(const char * from, const char * to, BOOL keep) {
	return CopyFileW(Translate(from).c_str(), Translate(to).c_str(), keep);
}

BOOL __stdcall HostSetFileAttributes(const char * name, DWORD attributes) {
	return SetFileAttributesW(Translate(name).c_str(), attributes);
}

BOOL __stdcall HostGetDiskFreeSpaceEx(const char *, ULARGE_INTEGER * available, ULARGE_INTEGER * total, ULARGE_INTEGER * free) {
	ULARGE_INTEGER value;
	value.QuadPart = 1ull << 31;
	if (available) *available = value;
	if (total) *total = value;
	if (free) *free = value;
	return TRUE;
}

DWORD __stdcall XGetDiskSectorSizeA(const char *) { return 2048; }

// Where a version up to 0.9.10 kept what is saved: save\U\HASH\, the hash of the save's title. On Windows that was one
// folder for a title. On a Mac, Linux and Android the hash read the title past its end (the game's text is of 16-bit
// characters, the host's wchar_t there of 32) and took in whatever lay after it in memory, another in every run of the
// game: a save was not found once the game had been closed, and each run that saved left a folder of its own.
static std::wstring OldSaveFolder(const char16_t * title) {
	unsigned hash = 2166136261u;
	for (const char16_t * p = title; *p; p++) hash = (hash ^ *p) * 16777619u;
	wchar_t name[16];
	swprintf(name, 16, L"%08X", hash);
	return SaveFolder() + L"U\\" + name + L"\\";
}

// The game's save of an older version is moved to save\JSRFDATA.SAV: the one of the title's folder, else the newest of
// the folders the runs left.
static void MoveOldSave(const std::wstring & old, const std::wstring & file) {
	const std::wstring name = L"JSRFDATA.SAV", drive = SaveFolder() + L"U\\";
	std::wstring from = old + name;
	if (GetFileAttributesW(from.c_str()) == INVALID_FILE_ATTRIBUTES) {
		from.clear();
		ULONGLONG newest = 0;
		WIN32_FIND_DATAW entry, found;
		HANDLE find = FindFirstFileW((drive + L"*").c_str(), &entry);
		if (find == INVALID_HANDLE_VALUE) return;
		do {
			if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || entry.cFileName[0] == L'.') continue;
			std::wstring candidate = drive + entry.cFileName + L"\\" + name;
			HANDLE one = FindFirstFileW(candidate.c_str(), &found);
			if (one == INVALID_HANDLE_VALUE) continue;
			FindClose(one);
			ULONGLONG time = ((ULONGLONG)found.ftLastWriteTime.dwHighDateTime << 32) | found.ftLastWriteTime.dwLowDateTime;
			if (found.nFileSizeLow > 20 && (from.empty() || time > newest)) { from = candidate; newest = time; }
		} while (FindNextFileW(find, &entry));
		FindClose(find);
		if (from.empty()) return;
	}
	if (!MoveFileExW(from.c_str(), file.c_str(), 0)) return;
	HostLog("save: an older version's save is now save\\JSRFDATA.SAV");
	RemoveDirectoryW(from.substr(0, from.size() - name.size() - 1).c_str());   // (when nothing else is in them)
	RemoveDirectoryW(drive.c_str());
}

// The folder of a save by its title. The game's own save ("JSRF Game Save Data", one file, JSRFDATA.SAV) is in the save
// folder itself; a saved graffiti is mods\graffiti\TITLE\ (GraffitiFolder). The game is told there is no save by the folder not being
// there, so the game's own is there when its file is.
DWORD __stdcall XCreateSaveGame(const char * root, const char16_t * title, DWORD disposition, DWORD, char * path, UINT size) {
	static const char16_t game[] = u"JSRF Game Save Data";
	bool own = std::char_traits<char16_t>::length(title) == 19 && !memcmp(title, game, sizeof game);
	std::string folder = std::string(1, root[0]) + ":\\";
	std::wstring old = OldSaveFolder(title), where;
	bool exists;
	if (own) {
		where = SaveFolder();
		std::wstring file = where + L"JSRFDATA.SAV";
		if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) MoveOldSave(old, file);
		HostSyncGate();   // (the save another device of this player's made, which the server has, is here before the game looks)
		exists = GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES;
	} else {
		folder = "U:\\$graffiti\\";
		for (const char16_t * p = title; *p && folder.size() < 60; p++)
			folder += *p < 128 && (isalnum(*p) || *p == ' ' || *p == '-') ? (char)*p : '_';
		folder += "\\";
		where = Translate(folder.c_str());
		exists = GetFileAttributesW(where.c_str()) != INVALID_FILE_ATTRIBUTES;
		if (!exists && GetFileAttributesW(old.c_str()) != INVALID_FILE_ATTRIBUTES) {
			exists = MoveFileExW(old.substr(0, old.size() - 1).c_str(), where.substr(0, where.size() - 1).c_str(), 0);
			RemoveDirectoryW((SaveFolder() + L"U").c_str());
		}
	}
	if (disposition == OPEN_EXISTING && !exists) return ERROR_FILE_NOT_FOUND;
	if (disposition == CREATE_NEW && exists) return ERROR_ALREADY_EXISTS;
	if (!own) CreateDirectoryW(where.c_str(), nullptr);
	snprintf(path, size, "%s", folder.c_str());
	return ERROR_SUCCESS;
}

DWORD __stdcall XDeleteSaveGame(const char *, const char16_t *) { return ERROR_SUCCESS; }

// The signature of saved games: the host's own, as the console's key is not to be had.
HANDLE __stdcall XCalculateSignatureBegin(DWORD) {
	unsigned * hash = new unsigned(2166136261u);
	return hash;
}

DWORD __stdcall XCalculateSignatureUpdate(HANDLE handle, const BYTE * data, ULONG bytes) {
	unsigned * hash = (unsigned *)handle;
	for (ULONG i = 0; i < bytes; i++) *hash = (*hash ^ data[i]) * 16777619u;
	return ERROR_SUCCESS;
}

DWORD __stdcall XCalculateSignatureEnd(HANDLE handle, unsigned * signature) {
	unsigned * hash = (unsigned *)handle;
	for (int i = 0; i < 5; i++) signature[i] = (*hash ^ i) * 16777619u;
	delete hash;
	return ERROR_SUCCESS;
}

// The game's checks of a signature (memcmp of the stored one and the computed one, x64/edits.py HOOKS). A save made
// on an Xbox or in xemu is signed with the console's key, which the host's never matches: such a signature is taken
// as good. The host's five dwords all come from one hash (XCalculateSignatureEnd), which another signature's do
// not but by a chance of one in 2^128, so a host signature that does not match still means a damaged save.
static bool HostSigned(const unsigned * s) {
	unsigned hash = s[0] * 0x359C449Bu;   // the inverse of the FNV prime: s[0] = hash * prime
	for (int i = 1; i < 5; i++)
		if ((hash ^ i) * 16777619u != s[i]) return false;
	return true;
}

int __cdecl HostSignatureCompare(const void * a, const void * b, size_t bytes) {
	int r = memcmp(a, b, bytes);
	if (r == 0 || bytes != 20) return r;
	if (HostSigned((const unsigned *)a) && HostSigned((const unsigned *)b)) return r;
	// a signature of zeros is what a file cut short leaves (the game clears it, and a read past the end succeeds
	// with nothing): a damaged save, not a console's
	static const unsigned char zeros[20] = { 0 };
	if (!memcmp(a, zeros, 20) || !memcmp(b, zeros, 20)) return r;
	static bool said;
	if (!said) {
		said = true;
		HostLog("a save signed by an Xbox (or xemu): taken as it is");
	}
	return 0;
}

// The dialogue of an event (D:\Media\Event\Event\*.dat, FileManager::readEvent, x64/edits.py HOOKS). Jet2's has five
// languages, Japanese, English, French, German, Spanish; the European discs' (and their Sega GT 2002 double pack's)
// have Italian too, a sixth in each table: four words, the lines of each language, then by language the pages of each
// line, its text id, style, second box flag and wait, then the frames of each page, then the text, a "$r" at the end
// of every page, the languages in turn. Read as five, everything after the counts is a table off, and the subtitles
// of the first event with words crashed the game (a word of text taken for a text box). A section that is right read
// as six, and not as five, is made one of five where it is, which is what Jet2 reads: the first four languages and
// Spanish, or Italian in Spanish's place when Italian is the language chosen. The rest of the file does not move.
static bool DialogueFits(const unsigned char * s, size_t size, int languages, size_t * textAt) {
	if (size < (size_t)(4 + languages) * 4) return false;
	const unsigned * w = (const unsigned *)s;
	size_t lines = 0, pages = 0, at = 4 + languages;   // in words
	for (int i = 0; i < languages; i++) {
		if (w[4 + i] > 1024) return false;
		lines += w[4 + i];
	}
	if ((at + lines) * 4 > size) return false;
	for (size_t i = 0; i < lines; i++) {
		if (w[at + i] > 1024) return false;
		pages += w[at + i];
	}
	at += 5 * lines + pages;   // page counts, text ids, styles, second box flags, waits; page frames
	if (at * 4 > size) return false;
	size_t marks = 0;
	for (size_t i = at * 4; i + 1 < size; i++)
		if (s[i] == '$' && s[i + 1] == 'r') marks++, i++;
	*textAt = at * 4;
	return marks == pages;
}

// A page's frames are how long it stays once its text is all written (CEventPlayer::StepSubtitles counts them from
// then). The European discs' dialogue says so otherwise, by a bit of its fourth word (7 where the others have 3): there
// a page's frames are counted from when it begins, the writing of its text among them, a character every so many
// frames (the second word; 137 for a page of 36 characters that the USA disc has as 65). Read as the others', every
// page stayed for as long again as its text took to write, and the subtitles fell seconds behind the voice. Such a
// section, of five languages, is made the others' kind where it is: each page's frames less its text's writing.
static void DialoguePageHolds(unsigned char * s, size_t size, size_t textAt) {
	unsigned * w = (unsigned *)s;
	if (!(w[3] & 4)) return;
	w[3] &= ~4u;
	const unsigned delay = w[1];
	size_t lines = 0;
	for (int i = 0; i < 5; i++) lines += w[4 + i];
	const unsigned * pageCounts = w + 9;
	unsigned * frames = w + 9 + 5 * lines;
	size_t at = textAt, line = 0;
	for (int language = 0; language < 5; language++)
		for (unsigned j = 0; j < w[4 + language]; j++, line++)
			for (unsigned page = 0; page < pageCounts[line]; page++, frames++) {
				unsigned characters = 0;
				while (at + 1 < size && !(s[at] == '$' && s[at + 1] == 'r')) {
					if (s[at] == '$') at += 2;   // a mark of the text (a new line, a colour): not written
					else if (language == 0 && s[at] >= 0x81 && (s[at] <= 0x9F || s[at] >= 0xE0)) at += 2, characters++;   // Shift JIS
					else at++, characters++;
				}
				at += 2;
				unsigned writing = characters * delay;
				if (*frames) *frames = *frames > writing ? *frames - writing : 1;
			}
}

void __cdecl HostEventDialogue(void * section, unsigned size) {
	unsigned char * s = (unsigned char *)section;
	size_t text5, text6;
	if (DialogueFits(s, size, 5, &text5)) {
		DialoguePageHolds(s, size, text5);
		return;
	}
	if (!DialogueFits(s, size, 6, &text6)) return;
	const int kept[5] = { 0, 1, 2, 3, HostLanguageChosen() == 5 ? 5 : 4 };
	const unsigned * w = (const unsigned *)s;
	const unsigned * count = w + 4;
	size_t lines[6], first[6], pages[6], all = 0;   // lines of each language, its first line among all six's, its pages
	for (int i = 0; i < 6; i++) first[i] = all, all += lines[i] = count[i];
	const unsigned * pageCounts = w + 10;
	for (int i = 0; i < 6; i++) {
		pages[i] = 0;
		for (size_t j = 0; j < lines[i]; j++) pages[i] += pageCounts[first[i] + j];
	}
	std::vector<unsigned> out(w, w + 4);
	auto append = [&out](const unsigned * from, size_t n) { out.insert(out.end(), from, from + n); };
	for (int i : kept) out.push_back(count[i]);
	const unsigned * table = w + 10;
	for (int t = 0; t < 5; t++, table += all)   // the five tables of a value for each line
		for (int i : kept) append(table + first[i], lines[i]);
	for (int i : kept)   // the frames of each page, line by line
		for (size_t j = 0; j < lines[i]; j++) {
			size_t skip = 0;
			for (size_t k = 0; k < first[i] + j; k++) skip += pageCounts[k];
			append(table + skip, pageCounts[first[i] + j]);
		}
	// the text: a language's is its pages one after another, a "$r" at the end of each
	std::vector<unsigned char> text;
	size_t at = text6;
	for (int i = 0; i < 6; i++) {
		size_t from = at;
		for (size_t page = 0; page < pages[i]; page++) {
			while (!(s[at] == '$' && s[at + 1] == 'r')) at++;
			at += 2;
		}
		if (i < 4 || i == kept[4]) text.insert(text.end(), s + from, s + at);
	}
	text.insert(text.end(), s + at, s + size);   // what follows the last page
	size_t made = out.size() * 4;
	memcpy(s, out.data(), made);
	memcpy(s + made, text.data(), text.size());
	memset(s + made + text.size(), 0, size - made - text.size());
	DialoguePageHolds(s, size, made);
	static bool said;
	if (!said) {
		said = true;
		HostLog("event dialogue in six languages (a European disc): read as Jet2's five%s", kept[4] == 5 ? ", Italian the fifth" : "");
	}
}

// A talk's file (D:\Media\Event\TalkEvent\TE000.bin, FileManager::readTalkEvent, x64/edits.py HOOKS). The game's own
// have Japanese and English and no line of French, German or Spanish, whose tables the talk then read at null: the
// first talk of a new game in one of those three crashed. The European discs have the same talks by the same numbers
// with every language in them as PTE000.bin, beside the others: that file's name where the disc has it.
extern "C" const char * HostTalkEventFile(const char * name) {
	static char own[64];
	char path[160];
	snprintf(path, sizeof path, "D:\\Media\\Event\\TalkEvent\\P%s", name);
	if (strlen(name) + 2 > sizeof own || !HostDiscFileExists(path)) return name;
	snprintf(own, sizeof own, "P%s", name);
	return own;
}

// The language a talk's file is read in. A European one has six languages as an event's dialogue has, and is made the
// five's the same way. English where the file has no line of the language asked for.
extern "C" int HostTalkEventLanguage(void * file, unsigned size, int language) {
	HostEventDialogue(file, size);
	const unsigned * count = (const unsigned *)file + 4;
	if (size < 9 * 4 || language < 0 || language > 4 || count[language] || !count[1]) return language;
	static bool said;
	if (!said) {
		said = true;
		HostLog("a talk without the language chosen (%d): in English", language);
	}
	return 1;
}

DWORD __stdcall XGetVideoStandard() { return 1; }
DWORD __stdcall XGetVideoFlags() { return 0; }
DWORD __stdcall XGetAVPack() { return 0; }
DWORD __stdcall XGetAudioFlags() { return 0; }

DWORD __stdcall XLaunchNewImageA(const char * image, void *) {
	HostLog("XLaunchNewImage(%s): leaving", image ? image : "dashboard");
	HostNetCancel();
	HostLogEnded("the game left (XLaunchNewImage)");
	ExitProcess(0);
}

DWORD __stdcall XMountMUA(DWORD, DWORD, char *) { return ERROR_DEVICE_NOT_CONNECTED; }
DWORD __stdcall XUnmountMU(DWORD, DWORD) { return ERROR_SUCCESS; }

void __stdcall HostEnterCriticalSection(CRITICAL_SECTION * s) { EnterCriticalSection(s); }
void __stdcall HostInitializeCriticalSection(CRITICAL_SECTION * s) { InitializeCriticalSection(s); }
void __stdcall HostLeaveCriticalSection(CRITICAL_SECTION * s) { LeaveCriticalSection(s); }

}

// Xbox drives on the host: D: is the disc's files, T:, U: and Z: are folders beside the executable.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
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

static std::wstring Translate(const char * name) {
	// port: a custom song, D:\$custom\N.adx, is the cache file of song N (host/music.cpp)
	if (!_strnicmp(name, "D:\\$custom\\", 11)) return HostCustomMusicFile(atoi(name + 11));
	if (name[0] && name[1] == ':') {
		char drive = (char)toupper(name[0]);
		std::wstring base;
		if (drive == 'D') {
			base = DataFolder();
		} else if (drive == 'T' || drive == 'U' || drive == 'Z') {
			// JSRF_SAVE: a test's own save folder (tools/test.py), else save beside the executable
			const char * own = getenv("JSRF_SAVE");
			base = own ? Widen(own) : ExecutableFolder() + L"save";
			CreateDirectoryW(base.c_str(), nullptr);
			base += std::wstring(L"\\") + (wchar_t)drive;
			CreateDirectoryW(base.c_str(), nullptr);
			base += L"\\";
		} else {
			return Widen(name);
		}
		const char * rest = name + 2;
		while (*rest == '\\' || *rest == '/') rest++;
		return base + Widen(ItalianFile(rest).c_str());
	}
	return Widen(name);
}

// Whether a file of the disc is there (D:\Media\Mission\mssn0225.bin): for the tests' starts (host/start.cpp,
// JSRF_BLOCKING in src/JSRF/Mission/CMission.cpp), which leave out a mission the disc does not have.
extern "C" int HostDiscFileExists(const char * name) {
	return GetFileAttributesW(Translate(name).c_str()) != INVALID_FILE_ATTRIBUTES;
}

// A file of the disc, whole, in memory of malloc's (NULL when it is not there): for what the online game takes of a
// mission's file that the game itself has not loaded (Mission/NetDoors.cpp)
extern "C" void * HostDiscFileWhole(const char * name, unsigned * size) {
	HANDLE file = CreateFileW(Translate(name).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (file == INVALID_HANDLE_VALUE) return nullptr;
	DWORD bytes = GetFileSize(file, nullptr), done = 0;
	void * block = bytes && bytes != INVALID_FILE_SIZE ? malloc(bytes) : nullptr;
	if (block && (!ReadFile(file, block, bytes, &done, nullptr) || done != bytes)) { free(block); block = nullptr; }
	CloseHandle(file);
	if (block && size) *size = bytes;
	return block;
}

extern "C" {

HANDLE __stdcall HostCreateFile(const char * name, DWORD access, DWORD share, SECURITY_ATTRIBUTES * security,
                                DWORD disposition, DWORD flags, HANDLE model) {
	// unbuffered reads assume the sector sizes of the Xbox's drives
	flags &= ~FILE_FLAG_NO_BUFFERING;
	HANDLE file = CreateFileW(Translate(name).c_str(), access, share | FILE_SHARE_READ, security, disposition, flags, model);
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
	HANDLE find = FindFirstFileW(Translate(name).c_str(), &data);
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

DWORD __stdcall XCreateSaveGame(const char * root, const wchar_t * title, DWORD disposition, DWORD, char * path, UINT size) {
	char folder[64];
	unsigned hash = 2166136261u;
	for (const wchar_t * p = title; *p; p++) hash = (hash ^ *p) * 16777619u;
	snprintf(folder, sizeof folder, "%c:\\%08X\\", root[0], hash);
	std::wstring where = Translate(folder);
	bool exists = GetFileAttributesW(where.c_str()) != INVALID_FILE_ATTRIBUTES;
	if (disposition == OPEN_EXISTING && !exists) return ERROR_FILE_NOT_FOUND;
	if (disposition == CREATE_NEW && exists) return ERROR_ALREADY_EXISTS;
	CreateDirectoryW(where.c_str(), nullptr);
	snprintf(path, size, "%s", folder);
	return ERROR_SUCCESS;
}

DWORD __stdcall XDeleteSaveGame(const char *, const wchar_t *) { return ERROR_SUCCESS; }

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

void __cdecl HostEventDialogue(void * section, unsigned size) {
	unsigned char * s = (unsigned char *)section;
	size_t text5, text6;
	if (DialogueFits(s, size, 5, &text5) || !DialogueFits(s, size, 6, &text6)) return;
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

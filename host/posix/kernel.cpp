// The functions of Windows' kernel that the game and the host call (posix/windows.h), on POSIX threads and files:
// handles, threads that can be suspended and resumed from outside, events and timers to wait for, calls queued for
// a thread's next alertable wait, files with Windows' paths, and the clocks.
//
// A handle is a small number, an index into a table, as Windows' handles are small numbers: the game keeps some in
// its 32-bit pointer fields, where a small number is kept as it is (p32.h).
#include <windows.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <atomic>
#include <new>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include "host.h"
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#ifdef __vita__
#include <psp2/kernel/threadmgr.h>   // sceKernelGetTLSAddr, for t_self below
#include "squeezed_file.h"           // (vita/src) the disc's files made small
#endif

extern "C" void * HostLowAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect);   // memory.cpp

namespace {

// ---- the lock of everything here, and suspension ---------------------------------------------------------------------
//
// SuspendThread stops another thread wherever it is, by a signal whose handler waits for the signal that resumes
// it. A thread is never stopped while it holds a lock of the host's (this file's, the heap's): everything would wait
// for it, for good if the game never resumes it. Such a thread is marked (KernelCritical), and stops itself when it
// lets the last lock go.

struct Object {
	enum Kind { THREAD, EVENT, TIMER, FILE, FIND } kind;
	int references = 1;
	explicit Object(Kind k) : kind(k) {}
	virtual ~Object() {}
};

struct Apc { PAPCFUNC routine; ULONG_PTR parameter; LPOVERLAPPED_COMPLETION_ROUTINE done; DWORD bytes; OVERLAPPED * overlapped; };

struct Thread : Object {
	Thread() : Object(THREAD) {}
	pthread_t thread {};
	DWORD id = 0;
	LPTHREAD_START_ROUTINE routine = nullptr;
	void * parameter = nullptr;
	void * stack = nullptr;
	DWORD exitCode = STILL_ACTIVE;
	bool done = false, joined = false, ours = false;
	int priority = 0;
	std::atomic<int> suspended { 0 };   // the count of SuspendThread
	std::atomic<int> critical { 0 };    // locks of the host's held
	std::atomic<bool> pending { false };   // asked to stop while it held one
	std::atomic<bool> parked { false };
#ifdef __vita__
	SceUID wake = sceKernelCreateSema("jet2 park", 0, 0, 1, nullptr);   // what it sleeps on while suspended (Park)
	~Thread() override { sceKernelDeleteSema(wake); }
#endif
	std::deque<Apc> calls;   // for its next alertable wait
	DWORD lastError = 0;
};

#ifdef __ANDROID__
// The app's own folder is the working folder, as the program's is on the others, before any constructor opens a file
// there (the log's, host/log.cpp)
__attribute__((constructor(101))) static void Home() {
	if (const char * home = getenv("JET2_HOME"))
		if (chdir(home)) {}
}

// (Android's runtime keeps SIGUSR1 for itself, blocked in every thread it starts; SIGRTMIN is past the C library's own)
#define SIGNAL_SUSPEND (SIGRTMIN + 6)
#define SIGNAL_RESUME (SIGRTMIN + 7)
#else
const int SIGNAL_SUSPEND = SIGUSR1, SIGNAL_RESUME = SIGUSR2;
#endif
pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t s_changed;   // anything that can be waited for changed
std::vector<Object *> s_handles;   // a handle is 4 * (index + 1)
std::vector<Thread *> s_ended;     // threads to join, and their stacks to free
std::atomic<DWORD> s_nextThreadId { 1000 };
#ifdef __vita__   // (no thread-local storage on the Vita: vita-elf-create cannot relocate it. A slot of the kernel's
namespace {       // own thread-local storage stands in, read and written through this the way t_self was. It has to
const int kSelfTlsKey = 10;  // (the kernel's own slots are 1-9 and newlib holds 137; 10-31 are nobody's)
struct SelfSlot {           // be the kernel's own slot and not a C library key: making a key allocates, and the
	operator Thread * () {   // game's malloc is the program's (crt.cpp's, wrapped at the link), so making one asks
		Thread * * slot = (Thread * *)sceKernelGetTLSAddr(kSelfTlsKey);   // the arena's lock, which asks who the
		return slot ? *slot : nullptr;   // thread is, which would wait for itself forever.
	}
	SelfSlot & operator=(Thread * thread) {
		if (Thread * * slot = (Thread * *)sceKernelGetTLSAddr(kSelfTlsKey)) *slot = thread;
		return *this;
	}
};
SelfSlot t_self;
}  // namespace
#else
thread_local Thread * t_self;
#endif

namespace {
// The record cannot come from the game's heap, nor be stored in the slot only after it is built: building one
// allocates (its deque of calls asks the C++ new, which is the game's malloc again), and the arena's lock asks
// who the thread is while it allocates — an empty slot would be asked again, and again, forever. A static pool
// answers instead. The slot is filled before the record is built, and the two fields a lock touches, critical
// and parked, stand before the deque in the struct, so they are initialized by the time the nested ask reads.
alignas(Thread) char s_selfPool[64 * sizeof(Thread)];
std::atomic<int> s_selfPoolNext { 0 };
}  // namespace

Thread * Self() {
	if (!t_self) {   // a thread the host did not start here: the first, or a library's
		Thread * thread = (Thread *)(s_selfPool + (s_selfPoolNext++ % 64) * sizeof(Thread));
		t_self = thread;
		new (thread) Thread;
		thread->thread = pthread_self();
		thread->id = s_nextThreadId++;
	}
	return t_self;
}

#ifdef __vita__
// The Vita has no signals: nothing here stops a thread from outside, and newlib's sigsuspend is only a name. A thread
// sleeps on a semaphore of its own instead, which ResumeThread signals: a signal that comes before the wait is kept,
// so it is not lost between the test and the wait. One suspended by another stops itself where it next can: when it
// lets the last of the host's locks go (Leave), or when it sleeps (SleepEx).
void Park(Thread * self) {
	self->parked = true;
	while (self->suspended > 0) sceKernelWaitSema(self->wake, 1, nullptr);
	self->parked = false;
}
#else
void Park(Thread * self) {
	// the resuming signal is blocked but while it is waited for, so it is not lost between the test and the wait
	sigset_t resume, old, waiting;
	sigemptyset(&resume);
	sigaddset(&resume, SIGNAL_RESUME);
	pthread_sigmask(SIG_BLOCK, &resume, &old);
	waiting = old;
	sigdelset(&waiting, SIGNAL_RESUME);
	self->parked = true;
	while (self->suspended > 0) sigsuspend(&waiting);
	self->parked = false;
	pthread_sigmask(SIG_SETMASK, &old, nullptr);
}

void OnSuspend(int) {
	int error = errno;
	Thread * self = t_self;
	if (self && self->suspended > 0) {
		if (self->critical > 0) self->pending = true;
		else Park(self);
	}
	errno = error;
}

void OnResume(int) {}
#endif

void Enter(Thread * self) { self->critical++; }
void Leave(Thread * self) {
	if (--self->critical == 0 && self->pending.exchange(false) && self->suspended > 0) Park(self);
}

struct Locked {
	Thread * self;
	Locked() : self(Self()) {
		Enter(self);
		pthread_mutex_lock(&s_lock);
	}
	~Locked() {
		pthread_mutex_unlock(&s_lock);
		Leave(self);
	}
};

struct Start {
	Start() {
		pthread_condattr_t attributes;
		pthread_condattr_init(&attributes);
#ifndef __APPLE__
		pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC);
#endif
		pthread_cond_init(&s_changed, &attributes);
#ifndef __vita__   // (the Vita suspends and resumes through the AppMgr's events, not signals: vita/src/lifecycle_vita.cpp)
		struct sigaction action = {};
		sigfillset(&action.sa_mask);
		action.sa_flags = SA_RESTART;
		action.sa_handler = OnSuspend;
		sigaction(SIGNAL_SUSPEND, &action, nullptr);
		action.sa_handler = OnResume;
		sigaction(SIGNAL_RESUME, &action, nullptr);
#endif
	}
};
void Started() { static Start start; }

// ---- handles ---------------------------------------------------------------------------------------------------------

HANDLE NewHandle(Object * object) {   // with the lock
	for (size_t i = 0; i < s_handles.size(); i++) {
		if (!s_handles[i]) {
			s_handles[i] = object;
			return (HANDLE)(uintptr_t)((i + 1) * 4);
		}
	}
	s_handles.push_back(object);
	return (HANDLE)(uintptr_t)(s_handles.size() * 4);
}

Object * Find(HANDLE handle) {   // with the lock
	uintptr_t value = (uintptr_t)handle;
	if (value == (uintptr_t)-2) return Self();   // GetCurrentThread
	if (!value || value % 4 || value / 4 > s_handles.size()) return nullptr;
	return s_handles[value / 4 - 1];
}

template <class T> T * FindKind(HANDLE handle, Object::Kind kind) {
	Object * object = Find(handle);
	return object && object->kind == kind ? (T *)object : nullptr;
}

struct Event : Object {
	Event() : Object(EVENT) {}
	bool manual = false, signaled = false;
};

struct Timer : Object {
	Timer() : Object(TIMER) {}
	bool set = false;
	uint64_t due = 0;   // nanoseconds of the monotonic clock
};

struct File : Object {
	File() : Object(FILE) {}
#ifdef __vita__
	~File() override { delete squeezed; if (fd >= 0) close(fd); }
	squeeze::File * squeezed = nullptr;   // the file is one vita/pack.py made small: read through this, its size (below) the disc's
#else
	~File() override { if (fd >= 0) close(fd); }
#endif
	int fd = -1;
	// a file inside the app's package (Packed): where in fd it is, its size (-1: fd is the file), and its file pointer
	int64_t base = 0, size = -1, at = 0;
};

struct Entry { std::string name; bool folder; uint64_t bytes; time_t written; };
struct Listing : Object {
	Listing() : Object(FIND) {}
	std::vector<Entry> entries;
	size_t next = 0;
};

uint64_t Nanoseconds() {
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000000000ull + now.tv_nsec;
}

// Waits for s_changed, at most until a time of the monotonic clock (0: for good). With the lock.
void WaitChanged(uint64_t until) {
	if (!until) {
		pthread_cond_wait(&s_changed, &s_lock);
		return;
	}
#ifdef __APPLE__
	uint64_t now = Nanoseconds();
	timespec span = { 0, 0 };
	if (until > now) span = { (time_t)((until - now) / 1000000000ull), (long)((until - now) % 1000000000ull) };
	pthread_cond_timedwait_relative_np(&s_changed, &s_lock, &span);
#else
	timespec at = { (time_t)(until / 1000000000ull), (long)(until % 1000000000ull) };
	pthread_cond_timedwait(&s_changed, &s_lock, &at);
#endif
}

void Release(Object * object) {   // with the lock
	if (--object->references > 0) return;
	if (object->kind == Object::THREAD) {
		Thread * thread = (Thread *)object;
		if (thread->ours && !thread->joined) return;   // kept until it is joined (s_ended)
	}
	delete object;
}

// ---- paths -------------------------------------------------------------------------------------------------------------
//
// A path of Windows': backslashes, and names that match whatever their case. The game asks for its files by the
// names its programmers typed, which are not always the disc's.

std::string Utf8(const wchar_t * wide) {
	std::string out;
	for (; *wide; wide++) {
		uint32_t c = (uint32_t)*wide;
		if (c == '\\') c = '/';
		if (c < 0x80) out += (char)c;
		else if (c < 0x800) out += (char)(0xC0 | c >> 6), out += (char)(0x80 | (c & 0x3F));
		else if (c < 0x10000) out += (char)(0xE0 | c >> 12), out += (char)(0x80 | (c >> 6 & 0x3F)), out += (char)(0x80 | (c & 0x3F));
		else out += (char)(0xF0 | c >> 18), out += (char)(0x80 | (c >> 12 & 0x3F)), out += (char)(0x80 | (c >> 6 & 0x3F)), out += (char)(0x80 | (c & 0x3F));
	}
	return out;
}

std::wstring Wide(const char * text, bool backslashes) {
	std::wstring out;
	const unsigned char * s = (const unsigned char *)text;
	while (*s) {
		uint32_t c = *s++;
		int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
		if (more) c &= 0x3F >> more;
		for (; more && (*s & 0xC0) == 0x80; more--) c = c << 6 | (*s++ & 0x3F);
		if (backslashes && c == '/') c = '\\';
		out += (wchar_t)c;
	}
	return out;
}

// A folder's names by their lower case, read again when the folder changed.
struct Folder { timespec changed; std::map<std::string, std::string> names; };
std::map<std::string, Folder> * s_folders;
pthread_mutex_t s_foldersLock = PTHREAD_MUTEX_INITIALIZER;

std::string Lower(const std::string & s) {
	std::string out = s;
	for (char & c : out) if (c >= 'A' && c <= 'Z') c += 32;
	return out;
}

// The name in folder that is name but for its case; name itself when there is none.
std::string InFolder(const std::string & folder, const std::string & name) {
	struct stat status;
	if (stat(folder.empty() ? "." : folder.c_str(), &status)) return name;
	pthread_mutex_lock(&s_foldersLock);
	if (!s_folders) s_folders = new std::map<std::string, Folder>;
	Folder & known = (*s_folders)[folder];
#ifdef __APPLE__
	timespec changed = status.st_mtimespec;
#elif defined(__vita__)
	timespec changed = { status.st_mtime, 0 };   // (newlib's stat counts the change in whole seconds)
#else
	timespec changed = status.st_mtim;
#endif
	if (known.changed.tv_sec != changed.tv_sec || known.changed.tv_nsec != changed.tv_nsec || known.names.empty()) {
		known.changed = changed;
		known.names.clear();
		if (DIR * dir = opendir(folder.empty() ? "." : folder.c_str())) {
			while (dirent * entry = readdir(dir)) known.names[Lower(entry->d_name)] = entry->d_name;
			closedir(dir);
		}
	}
	auto found = known.names.find(Lower(name));
	std::string out = found == known.names.end() ? name : found->second;
	pthread_mutex_unlock(&s_foldersLock);
	return out;
}

std::string Native(const wchar_t * name) {
	std::string path = Utf8(name);
	struct stat status;
	if (!stat(path.c_str(), &status)) return path;
	// part by part, each as its folder has it
	std::string out = path[0] == '/' ? "/" : "";
	size_t at = path[0] == '/' ? 1 : 0;
	while (at < path.size()) {
		size_t end = path.find('/', at);
		if (end == std::string::npos) end = path.size();
		std::string part = path.substr(at, end - at);
		if (!part.empty()) {
			std::string folder = out;
			if (folder.size() > 1 && folder.back() == '/') folder.pop_back();
			out += part == "." || part == ".." ? part : InFolder(folder, part);
			if (end < path.size()) out += '/';
		}
		at = end + 1;
	}
	return out;
}

#ifdef __ANDROID__
// ---- the game inside the app's package -----------------------------------------------------------------------------------
//
// An app made by a computer's launcher with the game in it (launch/apk.h) has the game folder as assets/game, uncompressed:
// its files are read where they are in the package, and are not on the device twice. They are the files of the game folder
// beside the program (JET2_HOME/game), where the host and the launcher look, unless there is a folder of that name.

struct PackedFile { std::string name; uint64_t header, size; };   // name: as the disc has it, without its folder
struct Package {
	int fd = -1;
	std::string root;                                              // JET2_HOME/game/, as the paths begin
	std::map<std::string, PackedFile> files;                       // by the path under root, in lower case
	std::map<std::string, std::map<std::string, bool>> folders;    // "", "media", ...: the names in each, true for a folder
};

const Package & Packed() {
	static const Package * package = [] {
		Package * p = new Package;
		const char * home = getenv("JET2_HOME"), * apk = getenv("JET2_APK");
		struct stat status;
		if (!home || !apk || !stat((std::string(home) + "/game/Media").c_str(), &status)) return p;
		int fd = open(apk, O_RDONLY | O_CLOEXEC);
		if (fd < 0 || fstat(fd, &status)) return p;
		// the zip's end, which says where its directory is (a package's comment is empty)
		auto u16 = [](const uint8_t * b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; };
		auto u32 = [&](const uint8_t * b) { return u16(b) | u16(b + 2) << 16; };
		uint8_t end[22];
		if (status.st_size < 22 || pread(fd, end, 22, status.st_size - 22) != 22 || u32(end) != 0x06054b50) {
			close(fd);
			return p;
		}
		std::vector<uint8_t> list(u32(end + 12));
		if (pread(fd, list.data(), list.size(), u32(end + 16)) != (ssize_t)list.size()) list.clear();
		static const char prefix[] = "assets/game/";
		const size_t skip = sizeof prefix - 1;
		for (size_t at = 0; at + 46 <= list.size() && u32(&list[at]) == 0x02014b50;) {
			const uint8_t * e = &list[at];
			size_t length = u16(e + 28), next = at + 46 + length + u16(e + 30) + u16(e + 32);
			if (next > list.size()) break;
			std::string path((const char *)e + 46, length);
			at = next;
			if (path.compare(0, skip, prefix) || u16(e + 10) != 0) continue;   // (stored ones only)
			path = path.substr(skip);
			std::string lower = Lower(path);
			size_t slash = path.find_last_of('/');
			p->files[lower] = { slash == std::string::npos ? path : path.substr(slash + 1), u32(e + 42), u32(e + 24) };
			// the file in its folder, and each folder in the one above
			for (bool folder = false;; folder = true) {
				slash = path.find_last_of('/');
				std::string above = slash == std::string::npos ? "" : path.substr(0, slash);
				p->folders[Lower(above)][slash == std::string::npos ? path : path.substr(slash + 1)] = folder;
				if (above.empty()) break;
				path = above;
			}
		}
		if (p->files.empty()) {
			close(fd);
			return p;
		}
		p->fd = fd;
		p->root = std::string(home) + "/game/";
		return p;
	}();
	return *package;
}

// The path under the packed game's folder, in lower case, of a path of Windows'; false when it is elsewhere
bool PackedPath(const std::string & path, std::string & under) {
	const Package & package = Packed();
	if (package.fd < 0) return false;
	std::string whole = path;
	while (whole.size() > 1 && whole.back() == '/') whole.pop_back();
	whole += '/';
	if (whole.compare(0, package.root.size(), package.root)) return false;
	under.clear();
	for (char c : Lower(whole.substr(package.root.size())))
		if (c != '/' || (!under.empty() && under.back() != '/')) under += c;
	if (!under.empty() && under.back() == '/') under.pop_back();
	return true;
}

// Where in the package a file's bytes begin: after its own header, whose length is said there alone
int64_t PackedBase(const PackedFile & file) {
	uint8_t h[30];
	if (pread(Packed().fd, h, 30, (off_t)file.header) != 30) return -1;
	return (int64_t)file.header + 30 + (h[26] | h[27] << 8) + (h[28] | h[29] << 8);
}

const PackedFile * FindPacked(const std::string & under) {
	auto found = Packed().files.find(under);
	return found == Packed().files.end() ? nullptr : &found->second;
}

// A packed file for the C library's functions
struct Stream { int64_t base, size, at; };
FILE * OpenPackedStream(const PackedFile & file) {
	Stream * stream = new Stream{ PackedBase(file), (int64_t)file.size, 0 };
	return funopen64(stream, [](void * cookie, char * out, int bytes) -> int {
		Stream * s = (Stream *)cookie;
		int64_t left = s->size - s->at;
		ssize_t got = left <= 0 ? 0 : pread(Packed().fd, out, (size_t)(bytes < left ? bytes : left), (off_t)(s->base + s->at));
		if (got > 0) s->at += got;
		return (int)got;
	}, nullptr, [](void * cookie, fpos64_t to, int from) -> fpos64_t {
		Stream * s = (Stream *)cookie;
		int64_t at = to + (from == SEEK_CUR ? s->at : from == SEEK_END ? s->size : 0);
		if (at < 0) {
			errno = EINVAL;
			return -1;
		}
		return s->at = at;
	}, [](void * cookie) -> int {
		delete (Stream *)cookie;
		return 0;
	});
}
#endif

DWORD ErrorOf(int error) {
	switch (error) {
		case ENOENT: return ERROR_FILE_NOT_FOUND;
		case ENOTDIR: return ERROR_PATH_NOT_FOUND;
		case EEXIST: return ERROR_ALREADY_EXISTS;
		case EACCES: case EPERM: return ERROR_ACCESS_DENIED;
		case ENOMEM: return ERROR_NOT_ENOUGH_MEMORY;
		case EBADF: return ERROR_INVALID_HANDLE;
		default: return ERROR_INVALID_PARAMETER;
	}
}

FILETIME FileTime(time_t seconds, long nanoseconds) {
	uint64_t ticks = ((uint64_t)seconds + 11644473600ull) * 10000000ull + nanoseconds / 100;
	return { (DWORD)ticks, (DWORD)(ticks >> 32) };
}

bool Matches(const char * mask, const char * name) {
	for (; *mask; mask++, name++) {
		if (*mask == '*') {
			for (mask++;; name++) {
				if (Matches(mask, name)) return true;
				if (!*name) return false;
			}
		}
		if (!*name) return false;
		if (*mask != '?' && tolower((unsigned char)*mask) != tolower((unsigned char)*name)) return false;
	}
	return !*name;
}

void Fill(WIN32_FIND_DATAW * data, const Entry & entry) {
	memset(data, 0, sizeof *data);
	data->dwFileAttributes = entry.folder ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_ARCHIVE;
	data->ftCreationTime = data->ftLastAccessTime = data->ftLastWriteTime = FileTime(entry.written, 0);
	data->nFileSizeHigh = (DWORD)(entry.bytes >> 32);
	data->nFileSizeLow = (DWORD)entry.bytes;
	std::wstring name = Wide(entry.name.c_str(), false);
	wcsncpy(data->cFileName, name.c_str(), MAX_PATH - 1);
}

// The 32-bit integers of a format of Windows' are said with an l (%ld, %lu, %lx), which is 64 bits to this system's
// library: the l goes. __int64's I64 is ll.
std::string Format(const char * format) {
	std::string out;
	for (const char * p = format; *p; p++) {
		out += *p;
		if (*p != '%') continue;
		if (p[1] == '%') {
			out += *++p;
			continue;
		}
		for (p++; *p && strchr("-+ #0123456789.*", *p); p++) out += *p;
		if (p[0] == 'I' && p[1] == '6' && p[2] == '4') {
			out += "ll";
			p += 3;
		} else if (p[0] == 'l' && p[1] != 'l' && strchr("diuxXo", p[1])) {
			p++;
		}
		if (!*p) break;
		out += *p;
	}
	return out;
}

#ifdef __vita__
}
void HostProfileThread(void * entry);   // vita/src/prof_vita.cpp
namespace {
#endif
void * ThreadMain(void * data) {
	Thread * self = (Thread *)data;
	t_self = self;
	if (self->suspended > 0) Park(self);   // created suspended
#ifdef __vita__
	HostProfileThread((void *)self->routine);
#endif
	DWORD code = self->routine(self->parameter);
	ExitThread(code);
	return nullptr;
}

void RunCalls(Thread * self, std::deque<Apc> & calls) {
	for (Apc & call : calls) {
		if (call.done) call.done(0, call.bytes, call.overlapped);
		else call.routine(call.parameter);
	}
}

}  // namespace

std::string HostNativePath(const wchar_t * name) { return Native(name); }

// Where the program's file really is, as the system writes a path: to run it again, to read it, for the libraries
// beside it. On a Mac that is inside Jet2.app, which GetModuleFileName leaves out.
std::string HostRealExecutable() {
	char path[4096] = "";
#ifdef __APPLE__
	uint32_t room = sizeof path;
	_NSGetExecutablePath(path, &room);
	char real[4096];
	if (realpath(path, real)) strcpy(path, real);
#elif !defined(__ANDROID__)
	ssize_t got = readlink("/proc/self/exe", path, sizeof path - 1);
	path[got < 0 ? 0 : got] = 0;
#endif
	return path;
}


FILE * _wfopen(const wchar_t * name, const wchar_t * mode) {
	char narrow[8] = "";
	for (int i = 0; i < 7 && mode[i]; i++) narrow[i] = (char)mode[i];
#ifdef __ANDROID__
	std::string under;
	if (PackedPath(Utf8(name), under)) {
		const PackedFile * file = narrow[0] == 'r' && !strchr(narrow, '+') ? FindPacked(under) : nullptr;
		if (file) return OpenPackedStream(*file);
		errno = ENOENT;
		return nullptr;
	}
#endif
	return fopen(Native(name).c_str(), narrow);
}

// A lock of the host's is taken (+1) or let go (-1): the thread is not stopped by SuspendThread between the two.
extern "C" void KernelCritical(int change) {
	Thread * self = Self();
	if (change > 0) Enter(self);
	else Leave(self);
}

extern "C" {

// ---- handles ---------------------------------------------------------------------------------------------------------

BOOL CloseHandle(HANDLE handle) {
	Locked locked;
	uintptr_t value = (uintptr_t)handle;
	if (!value || value % 4 || value / 4 > s_handles.size() || !s_handles[value / 4 - 1]) return FALSE;
	Release(s_handles[value / 4 - 1]);
	s_handles[value / 4 - 1] = nullptr;
	return TRUE;
}

BOOL DuplicateHandle(HANDLE, HANDLE from, HANDLE, HANDLE * to, DWORD, BOOL, DWORD) {
	Locked locked;
	Object * object = Find(from);
	if (!object) return FALSE;
	object->references++;
	*to = NewHandle(object);
	return TRUE;
}

DWORD GetLastError(void) { return Self()->lastError; }
void SetLastError(DWORD error) { Self()->lastError = error; }

// ---- threads -----------------------------------------------------------------------------------------------------------

// A thread's stack is the arena's (memory.cpp): the game keeps pointers to what is on its stacks.
HANDLE KernelCreateThread(SECURITY_ATTRIBUTES *, SIZE_T, LPTHREAD_START_ROUTINE routine, void * parameter, DWORD flags, DWORD * id) {
	Started();
	const size_t STACK_BYTES = 1 << 20;
	std::vector<Thread *> ended;
	{
		Locked locked;
		ended.swap(s_ended);
	}
	for (Thread * thread : ended) {
		pthread_join(thread->thread, nullptr);
		KernelVirtualFree(thread->stack, 0, MEM_RELEASE);
		Locked locked;
		thread->joined = true;
		if (thread->references <= 0) delete thread;
	}
	Thread * thread = new Thread;
	thread->routine = routine;
	thread->parameter = parameter;
	thread->ours = true;
	thread->id = s_nextThreadId++;
	thread->suspended = flags & CREATE_SUSPENDED ? 1 : 0;
	thread->stack = HostLowAlloc(nullptr, STACK_BYTES, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (!thread->stack) HostFatal("no room in the arena for a thread's stack");
	pthread_attr_t attributes;
	pthread_attr_init(&attributes);
	pthread_attr_setstack(&attributes, thread->stack, STACK_BYTES);
	HANDLE handle;
	{
		Locked locked;
		handle = NewHandle(thread);
	}
	if (id) *id = thread->id;
	if (pthread_create(&thread->thread, &attributes, ThreadMain, thread)) HostFatal("a thread could not be started (%d)", errno);
	pthread_attr_destroy(&attributes);
	return handle;
}

void ExitThread(DWORD code) {
	Thread * self = Self();
	{
		Locked locked;
		self->exitCode = code;
		self->done = true;
		if (self->ours) s_ended.push_back(self);
		pthread_cond_broadcast(&s_changed);
	}
	pthread_exit(nullptr);
}

BOOL GetExitCodeThread(HANDLE handle, DWORD * code) {
	Locked locked;
	Thread * thread = FindKind<Thread>(handle, Object::THREAD);
	if (!thread) return FALSE;
	*code = thread->exitCode;
	return TRUE;
}

HANDLE GetCurrentThread(void) { return (HANDLE)(intptr_t)-2; }
HANDLE GetCurrentProcess(void) { return (HANDLE)(intptr_t)-1; }
DWORD GetCurrentThreadId(void) { return Self()->id; }
DWORD GetCurrentProcessId(void) { return (DWORD)getpid(); }

DWORD GetThreadId(HANDLE handle) {
	Locked locked;
	Thread * thread = FindKind<Thread>(handle, Object::THREAD);
	return thread ? thread->id : 0;
}

DWORD SuspendThread(HANDLE handle) {
	Started();
	Thread * self = Self();
	Thread * thread;
	int before;
	{
		Locked locked;
		thread = FindKind<Thread>(handle, Object::THREAD);
		if (!thread || thread->done) return (DWORD)-1;
		before = thread->suspended++;
		thread->references++;
	}
	if (thread == self) {
		Park(self);
	} else if (before == 0) {
#ifdef __vita__
		thread->pending = true;   // it stops itself (Park): there is nothing to wait for that could be counted on
#else
		// until it has stopped: what the caller does next counts on it
		pthread_kill(thread->thread, SIGNAL_SUSPEND);
		while (!thread->parked && !thread->done && thread->suspended > 0) sched_yield();
#endif
	}
	Locked locked;
	Release(thread);
	return (DWORD)before;
}

DWORD ResumeThread(HANDLE handle) {
	Started();
	Locked locked;
	Thread * thread = FindKind<Thread>(handle, Object::THREAD);
	if (!thread) return (DWORD)-1;
	int before = thread->suspended;
	if (before > 0 && --thread->suspended == 0 && !thread->done) {
#ifdef __vita__
		sceKernelSignalSema(thread->wake, 1);
#else
		pthread_kill(thread->thread, SIGNAL_RESUME);
#endif
	}
	return (DWORD)before;
}

BOOL SetThreadPriority(HANDLE handle, int priority) {
	Locked locked;
	Thread * thread = FindKind<Thread>(handle, Object::THREAD);
	if (thread) thread->priority = priority;
	return thread != nullptr;
}

int GetThreadPriority(HANDLE handle) {
	Locked locked;
	Thread * thread = FindKind<Thread>(handle, Object::THREAD);
	return thread ? thread->priority : 0;
}

BOOL SetThreadPriorityBoost(HANDLE, BOOL) { return TRUE; }

BOOL QueryThreadCycleTime(HANDLE, ULONG64 * cycles) {
	timespec used;
#ifdef __vita__   // (newlib knows no per-thread clock; the kernel's record of the thread has the microseconds it ran)
	SceKernelThreadInfo info = {};
	info.size = sizeof info;
	uint64_t ran = sceKernelGetThreadInfo(sceKernelGetThreadId(), &info) < 0 ? 0 : info.runClocks;
	used = { time_t(ran / 1000000), long(ran % 1000000 * 1000) };
#else
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &used);
#endif
	*cycles = (ULONG64)used.tv_sec * 1000000000ull + used.tv_nsec;
	return TRUE;
}

DWORD QueueUserAPC(PAPCFUNC routine, HANDLE handle, ULONG_PTR parameter) {
	Locked locked;
	Thread * thread = FindKind<Thread>(handle, Object::THREAD);
	if (!thread || thread->done) return 0;
	thread->calls.push_back({ routine, parameter, nullptr, 0, nullptr });
	pthread_cond_broadcast(&s_changed);
	return 1;
}

// ---- waits -------------------------------------------------------------------------------------------------------------

HANDLE CreateEventA(SECURITY_ATTRIBUTES *, BOOL manual, BOOL signaled, const char *) {
	Started();
	Event * event = new Event;
	event->manual = manual != 0;
	event->signaled = signaled != 0;
	Locked locked;
	return NewHandle(event);
}

HANDLE CreateEventW(SECURITY_ATTRIBUTES * security, BOOL manual, BOOL signaled, const wchar_t *) {
	return CreateEventA(security, manual, signaled, nullptr);
}

BOOL SetEvent(HANDLE handle) {
	Locked locked;
	Event * event = FindKind<Event>(handle, Object::EVENT);
	if (!event) return FALSE;
	event->signaled = true;
	pthread_cond_broadcast(&s_changed);
	return TRUE;
}

BOOL ResetEvent(HANDLE handle) {
	Locked locked;
	Event * event = FindKind<Event>(handle, Object::EVENT);
	if (!event) return FALSE;
	event->signaled = false;
	return TRUE;
}

HANDLE CreateWaitableTimerExW(SECURITY_ATTRIBUTES *, const wchar_t *, DWORD, DWORD) {
	Started();
	Locked locked;
	return NewHandle(new Timer);
}

// due: a negative count of 100 ns from now, as the host sets its timers
BOOL SetWaitableTimer(HANDLE handle, const LARGE_INTEGER * due, LONG, void *, void *, BOOL) {
	Locked locked;
	Timer * timer = FindKind<Timer>(handle, Object::TIMER);
	if (!timer) return FALSE;
	timer->set = true;
	timer->due = Nanoseconds() + (due->QuadPart < 0 ? (uint64_t)-due->QuadPart * 100 : 0);
	pthread_cond_broadcast(&s_changed);
	return TRUE;
}

DWORD WaitForMultipleObjectsEx(DWORD count, const HANDLE * handles, BOOL all, DWORD milliseconds, BOOL alertable) {
	Started();
	Thread * self = Self();
	uint64_t deadline = milliseconds == INFINITE ? 0 : Nanoseconds() + (uint64_t)milliseconds * 1000000ull;
	std::deque<Apc> calls;
	DWORD result;
	{
		Locked locked;
		for (;;) {
			if (alertable && !self->calls.empty()) {
				calls.swap(self->calls);
				result = WAIT_IO_COMPLETION;
				break;
			}
			uint64_t now = Nanoseconds(), next = deadline;
			DWORD ready = 0, first = count;
			bool bad = false;
			for (DWORD i = 0; i < count; i++) {
				Object * object = Find(handles[i]);
				bool is = false;
				if (!object) bad = true;
				else if (object->kind == Object::EVENT) is = ((Event *)object)->signaled;
				else if (object->kind == Object::THREAD) is = ((Thread *)object)->done;
				else if (object->kind == Object::TIMER) {
					Timer * timer = (Timer *)object;
					is = timer->set && now >= timer->due;
					if (timer->set && !is && (!next || timer->due < next)) next = timer->due;
				}
				if (is) {
					ready++;
					if (first == count) first = i;
				}
			}
			if (bad) {
				result = WAIT_FAILED;
				break;
			}
			if (count && (all ? ready == count : ready > 0)) {
				for (DWORD i = all ? 0 : first; i < (all ? count : first + 1); i++) {   // what is waited for and got is taken
					Object * object = Find(handles[i]);
					if (object->kind == Object::EVENT && !((Event *)object)->manual) ((Event *)object)->signaled = false;
					if (object->kind == Object::TIMER) ((Timer *)object)->set = false;
				}
				result = WAIT_OBJECT_0 + (all ? 0 : first);
				break;
			}
			if (deadline && now >= deadline) {
				result = WAIT_TIMEOUT;
				break;
			}
			WaitChanged(next);
		}
	}
	if (result == WAIT_IO_COMPLETION) RunCalls(self, calls);
	return result;
}

DWORD WaitForMultipleObjects(DWORD count, const HANDLE * handles, BOOL all, DWORD milliseconds) {
	uint64_t t0 = Nanoseconds();   // (temporary: who waits eight seconds at a time?)
	DWORD r = WaitForMultipleObjectsEx(count, handles, all, milliseconds, FALSE);
	uint64_t ms = (Nanoseconds() - t0) / 1000000ull;
	if (ms > 1000) HostLog("waited %llu ms on %u handles from %p", ms, count, __builtin_return_address(0));
	return r;
}
DWORD WaitForSingleObjectEx(HANDLE handle, DWORD milliseconds, BOOL alertable) {
	return WaitForMultipleObjectsEx(1, &handle, FALSE, milliseconds, alertable);
}
DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds) {
	uint64_t t0 = Nanoseconds();
	DWORD r = WaitForMultipleObjectsEx(1, &handle, FALSE, milliseconds, FALSE);
	uint64_t ms = (Nanoseconds() - t0) / 1000000ull;
	if (ms > 1000) HostLog("waited %llu ms on handle %p from %p", ms, handle, __builtin_return_address(0));
	return r;
}

DWORD SleepEx(DWORD milliseconds, BOOL alertable) {
#ifdef __vita__
	{   // suspended by another: here is where it stops (Park)
		Thread * self = Self();
		if (self->critical == 0 && self->pending.exchange(false) && self->suspended > 0) Park(self);
	}
#endif
	if (alertable) {
		DWORD result = WaitForMultipleObjectsEx(0, nullptr, FALSE, milliseconds, TRUE);
		return result == WAIT_IO_COMPLETION ? WAIT_IO_COMPLETION : 0;
	}
	if (!milliseconds) {
		SwitchToThread();
		return 0;
	}
	uint64_t t0 = Nanoseconds();   // (temporary: who sleeps eight seconds?)
	timespec span = { (time_t)(milliseconds / 1000), (long)(milliseconds % 1000) * 1000000 };
	while (nanosleep(&span, &span) && errno == EINTR) {}
	uint64_t ms = (Nanoseconds() - t0) / 1000000ull;
	if (ms > 1000) HostLog("slept %llu ms (asked %u) from %p", ms, milliseconds, __builtin_return_address(0));
	return 0;
}
void Sleep(DWORD milliseconds) { SleepEx(milliseconds, FALSE); }
#ifdef __vita__   // (its yield is to threads of the same priority alone; a delay lets any run)
BOOL SwitchToThread(void) { sceKernelDelayThread(50); return TRUE; }
#else
BOOL SwitchToThread(void) { sched_yield(); return TRUE; }
#endif

// A critical section's lock is made when it is first used: the game has some it never initializes.
static pthread_mutex_t * LockOf(void ** slot, bool recursive) {
	void * lock = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
	if (lock) return (pthread_mutex_t *)lock;
	pthread_mutex_t * made = (pthread_mutex_t *)KernelHeapAlloc(nullptr, HEAP_ZERO_MEMORY, sizeof(pthread_mutex_t));
	pthread_mutexattr_t attributes;
	pthread_mutexattr_init(&attributes);
	if (recursive) pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(made, &attributes);
	void * expected = nullptr;
	if (!__atomic_compare_exchange_n(slot, &expected, (void *)made, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
		pthread_mutex_destroy(made);
		KernelHeapFree(nullptr, 0, made);
		return (pthread_mutex_t *)expected;
	}
	return made;
}

void InitializeCriticalSection(CRITICAL_SECTION * section) {
	section->lock = nullptr;
	LockOf(&section->lock, true);
}
void EnterCriticalSection(CRITICAL_SECTION * section) { pthread_mutex_lock(LockOf(&section->lock, true)); }
void LeaveCriticalSection(CRITICAL_SECTION * section) { pthread_mutex_unlock(LockOf(&section->lock, true)); }
void DeleteCriticalSection(CRITICAL_SECTION * section) {
	if (!section->lock) return;
	pthread_mutex_destroy((pthread_mutex_t *)section->lock);
	KernelHeapFree(nullptr, 0, section->lock);
	section->lock = nullptr;
}

void AcquireSRWLockExclusive(SRWLOCK * lock) { pthread_mutex_lock(LockOf(&lock->lock, false)); }
void ReleaseSRWLockExclusive(SRWLOCK * lock) { pthread_mutex_unlock(LockOf(&lock->lock, false)); }
void AcquireSRWLockShared(SRWLOCK * lock) { AcquireSRWLockExclusive(lock); }
void ReleaseSRWLockShared(SRWLOCK * lock) { ReleaseSRWLockExclusive(lock); }

static pthread_cond_t * ConditionOf(CONDITION_VARIABLE * variable) {
	void * condition = __atomic_load_n(&variable->condition, __ATOMIC_ACQUIRE);
	if (condition) return (pthread_cond_t *)condition;
	pthread_cond_t * made = (pthread_cond_t *)KernelHeapAlloc(nullptr, HEAP_ZERO_MEMORY, sizeof(pthread_cond_t));
	pthread_condattr_t attributes;
	pthread_condattr_init(&attributes);
#ifndef __APPLE__
	pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC);
#endif
	pthread_cond_init(made, &attributes);
	void * expected = nullptr;
	if (!__atomic_compare_exchange_n(&variable->condition, &expected, (void *)made, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
		pthread_cond_destroy(made);
		KernelHeapFree(nullptr, 0, made);
		return (pthread_cond_t *)expected;
	}
	return made;
}

BOOL SleepConditionVariableSRW(CONDITION_VARIABLE * variable, SRWLOCK * lock, DWORD milliseconds, ULONG) {
	pthread_cond_t * condition = ConditionOf(variable);
	pthread_mutex_t * mutex = LockOf(&lock->lock, false);
	if (milliseconds == INFINITE) return pthread_cond_wait(condition, mutex) == 0;
#ifdef __APPLE__
	timespec span = { (time_t)(milliseconds / 1000), (long)(milliseconds % 1000) * 1000000 };
	return pthread_cond_timedwait_relative_np(condition, mutex, &span) == 0;
#else
	uint64_t until = Nanoseconds() + (uint64_t)milliseconds * 1000000ull;
	timespec at = { (time_t)(until / 1000000000ull), (long)(until % 1000000000ull) };
	return pthread_cond_timedwait(condition, mutex, &at) == 0;
#endif
}
void WakeConditionVariable(CONDITION_VARIABLE * variable) { pthread_cond_signal(ConditionOf(variable)); }
void WakeAllConditionVariable(CONDITION_VARIABLE * variable) { pthread_cond_broadcast(ConditionOf(variable)); }

// ---- time --------------------------------------------------------------------------------------------------------------

ULONGLONG GetTickCount64(void) { return Nanoseconds() / 1000000ull; }
DWORD GetTickCount(void) { return (DWORD)GetTickCount64(); }
BOOL QueryPerformanceCounter(LARGE_INTEGER * count) {
	count->QuadPart = (LONGLONG)(Nanoseconds() / 100);   // Windows' own unit, 100 ns
	return TRUE;
}
BOOL QueryPerformanceFrequency(LARGE_INTEGER * frequency) {
	frequency->QuadPart = 10000000;
	return TRUE;
}

void GetLocalTime(SYSTEMTIME * out) {
	timeval now;
	gettimeofday(&now, nullptr);
	tm local;
	localtime_r(&now.tv_sec, &local);
	*out = { (WORD)(local.tm_year + 1900), (WORD)(local.tm_mon + 1), (WORD)local.tm_wday, (WORD)local.tm_mday, (WORD)local.tm_hour,
	         (WORD)local.tm_min, (WORD)local.tm_sec, (WORD)(now.tv_usec / 1000) };
}

void GetSystemTimeAsFileTime(FILETIME * out) {
	timeval now;
	gettimeofday(&now, nullptr);
	*out = FileTime(now.tv_sec, now.tv_usec * 1000);
}

// ---- files -------------------------------------------------------------------------------------------------------------

HANDLE CreateFileW(const wchar_t * name, DWORD access, DWORD, SECURITY_ATTRIBUTES *, DWORD disposition, DWORD, HANDLE) {
#ifdef __ANDROID__
	std::string under;
	if (PackedPath(Utf8(name), under)) {
		const PackedFile * packed = access & GENERIC_WRITE ? nullptr : FindPacked(under);
		int64_t base = packed ? PackedBase(*packed) : -1;
		int own = base < 0 ? -1 : fcntl(Packed().fd, F_DUPFD_CLOEXEC, 0);
		if (own < 0) {
			SetLastError(packed ? ERROR_INVALID_HANDLE : ERROR_FILE_NOT_FOUND);
			return INVALID_HANDLE_VALUE;
		}
		File * file = new File;
		file->fd = own;
		file->base = base;
		file->size = (int64_t)packed->size;
		Locked locked;
		return NewHandle(file);
	}
#endif
	std::string path = Native(name);
	int flags = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
	switch (disposition) {
		case CREATE_NEW: flags |= O_CREAT | O_EXCL; break;
		case CREATE_ALWAYS: flags |= O_CREAT | O_TRUNC; break;
		case OPEN_ALWAYS: flags |= O_CREAT; break;
		case TRUNCATE_EXISTING: flags |= O_TRUNC; break;
	}
	int fd = open(path.c_str(), flags | O_CLOEXEC, 0644);
	struct stat status;
	if (fd >= 0 && !fstat(fd, &status) && S_ISDIR(status.st_mode)) {
		close(fd);
		fd = -1;
		errno = EACCES;
	}
	if (fd < 0) {
		SetLastError(ErrorOf(errno));
		return INVALID_HANDLE_VALUE;
	}
	File * file = new File;
	file->fd = fd;
#ifdef __vita__
	if (!(access & GENERIC_WRITE)) {
		file->squeezed = squeeze::File::Open(fd);
		if (file->squeezed) file->size = file->squeezed->size;
		else lseek(fd, 0, SEEK_SET);
	}
#endif
	Locked locked;
	return NewHandle(file);
}

#ifdef __ANDROID__
// A file the system opened for the app, the disc image picked (launch/launcher.cpp): it is closed with the handle
HANDLE HostHandleOfFd(int fd) {
	File * file = new File;
	file->fd = fd;
	Locked locked;
	return NewHandle(file);
}
#endif

static int FdOf(HANDLE handle) {
	Locked locked;
	File * file = FindKind<File>(handle, Object::FILE);
	return file ? file->fd : -1;
}

// A read or write with an OVERLAPPED is at its offset and is done when this returns: its event is set, and what
// asks later whether it is done is told so.
BOOL KernelReadFile(HANDLE handle, void * buffer, DWORD bytes, DWORD * done, OVERLAPPED * overlapped) {
	const DWORD wanted = bytes;
	int fd = -1;
	int64_t base = 0, size = -1, from = 0;
#ifdef __vita__
	squeeze::File * squeezed = nullptr;
#endif
	{
		Locked locked;
		if (File * file = FindKind<File>(handle, Object::FILE)) {
			fd = file->fd, base = file->base, size = file->size;
#ifdef __vita__
			squeezed = file->squeezed;
#endif
			if (size >= 0) {   // inside the package: no further than its own end, from its own pointer
				from = overlapped ? (int64_t)((uint64_t)overlapped->OffsetHigh << 32 | overlapped->Offset) : file->at;
				int64_t left = from < size ? size - from : 0;
				if (bytes > left) bytes = (DWORD)left;
				if (!overlapped) file->at += bytes;
			}
		}
	}
	if (fd < 0) {
		SetLastError(ERROR_INVALID_HANDLE);
		return FALSE;
	}
#ifdef __vita__
	const uint64_t began = Nanoseconds();
#endif
	ssize_t total = 0;
	while ((DWORD)total < bytes) {
#ifdef __vita__
		ssize_t got = squeezed ? squeezed->Read((char *)buffer + total, bytes - total, from + total) : size >= 0 ? pread(fd, (char *)buffer + total, bytes - total, (off_t)(base + from + total))
#else
		ssize_t got = size >= 0 ? pread(fd, (char *)buffer + total, bytes - total, (off_t)(base + from + total))
#endif
		            : overlapped ? pread(fd, (char *)buffer + total, bytes - total, (off_t)(((uint64_t)overlapped->OffsetHigh << 32 | overlapped->Offset) + total))
		                         : read(fd, (char *)buffer + total, bytes - total);
		if (got < 0 && errno == EINTR) continue;
		if (got < 0) {
			SetLastError(ErrorOf(errno));
			return FALSE;
		}
		if (!got) break;
		total += got;
	}
	if (done) *done = (DWORD)total;
#ifdef __vita__
	{   // what the card takes, said once a second while it is much
		static uint64_t since, spent, most;
		static unsigned reads, kilobytes;
		uint64_t now = Nanoseconds(), took = now - began;
		spent += took, reads++, kilobytes += (unsigned)total >> 10;
		if (took > most) most = took;
		if (now - since > 1000000000ull) {
			if (spent > 100000000ull) HostLog("files: %u reads, %u KB in %u ms, the longest %u", reads, kilobytes, (unsigned)(spent / 1000000), (unsigned)(most / 1000000));
			since = now, spent = most = 0, reads = kilobytes = 0;
		}
	}
#endif
	if (overlapped) {
		overlapped->Internal = 0;
		overlapped->InternalHigh = (ULONG_PTR)total;
		if (overlapped->hEvent) SetEvent(overlapped->hEvent);
		if (!total && wanted) {
			SetLastError(ERROR_HANDLE_EOF);
			return FALSE;
		}
	}
	return TRUE;
}

BOOL KernelWriteFile(HANDLE handle, const void * buffer, DWORD bytes, DWORD * done, OVERLAPPED * overlapped) {
	int fd = FdOf(handle);
	if (fd < 0) {
		SetLastError(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	ssize_t total = 0;
	while ((DWORD)total < bytes) {
		ssize_t put = overlapped ? pwrite(fd, (const char *)buffer + total, bytes - total, (off_t)(((uint64_t)overlapped->OffsetHigh << 32 | overlapped->Offset) + total))
		                         : write(fd, (const char *)buffer + total, bytes - total);
		if (put < 0 && errno == EINTR) continue;
		if (put < 0) {
			SetLastError(ErrorOf(errno));
			return FALSE;
		}
		total += put;
	}
	if (done) *done = (DWORD)total;
	if (overlapped) {
		overlapped->Internal = 0;
		overlapped->InternalHigh = (ULONG_PTR)total;
		if (overlapped->hEvent) SetEvent(overlapped->hEvent);
	}
	return TRUE;
}

// The read is done here, and its routine is called at the thread's next alertable wait, as Windows calls it.
BOOL ReadFileEx(HANDLE handle, void * buffer, DWORD bytes, OVERLAPPED * overlapped, LPOVERLAPPED_COMPLETION_ROUTINE routine) {
	HANDLE event = overlapped->hEvent;   // the caller's own word here, not an event
	overlapped->hEvent = nullptr;
	DWORD done = 0;
	BOOL ok = KernelReadFile(handle, buffer, bytes, &done, overlapped);
	overlapped->hEvent = event;
	if (!ok && GetLastError() != ERROR_HANDLE_EOF) return FALSE;
	Thread * self = Self();
	Locked locked;
	self->calls.push_back({ nullptr, 0, routine, done, overlapped });
	return TRUE;
}

BOOL GetOverlappedResult(HANDLE, OVERLAPPED * overlapped, DWORD * bytes, BOOL) {
	if (bytes) *bytes = (DWORD)overlapped->InternalHigh;
	return TRUE;
}

BOOL SetFilePointerEx(HANDLE handle, LARGE_INTEGER distance, LARGE_INTEGER * now, DWORD method) {
	int fd = FdOf(handle);
	{
		Locked locked;
		File * file = FindKind<File>(handle, Object::FILE);
		if (file && file->size >= 0) {
			int64_t to = distance.QuadPart + (method == FILE_BEGIN ? 0 : method == FILE_CURRENT ? file->at : file->size);
			if (to < 0) {
				locked.self->lastError = ERROR_INVALID_PARAMETER;
				return FALSE;
			}
			file->at = to;
			if (now) now->QuadPart = to;
			return TRUE;
		}
	}
	off_t at = fd < 0 ? -1 : lseek(fd, (off_t)distance.QuadPart, method == FILE_BEGIN ? SEEK_SET : method == FILE_CURRENT ? SEEK_CUR : SEEK_END);
	if (at < 0) {
		SetLastError(fd < 0 ? ERROR_INVALID_HANDLE : ErrorOf(errno));
		return FALSE;
	}
	if (now) now->QuadPart = at;
	return TRUE;
}

DWORD SetFilePointer(HANDLE handle, LONG distance, LONG * high, DWORD method) {
	LARGE_INTEGER to, now;
	to.QuadPart = high ? (LONGLONG)((uint64_t)(DWORD)*high << 32 | (DWORD)distance) : (LONGLONG)distance;
	if (!SetFilePointerEx(handle, to, &now, method)) return INVALID_SET_FILE_POINTER;
	if (high) *high = now.HighPart;
	SetLastError(NO_ERROR);
	return now.LowPart;
}

BOOL GetFileSizeEx(HANDLE handle, LARGE_INTEGER * size) {
	{
		Locked locked;
		File * file = FindKind<File>(handle, Object::FILE);
		if (file && file->size >= 0) {
			size->QuadPart = file->size;
			return TRUE;
		}
	}
	struct stat status;
	int fd = FdOf(handle);
	if (fd < 0 || fstat(fd, &status)) {
		SetLastError(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	size->QuadPart = status.st_size;
	return TRUE;
}

DWORD GetFileSize(HANDLE handle, DWORD * high) {
	LARGE_INTEGER size;
	if (!GetFileSizeEx(handle, &size)) return INVALID_FILE_SIZE;
	if (high) *high = (DWORD)size.HighPart;
	return size.LowPart;
}

BOOL FlushFileBuffers(HANDLE handle) {
	int fd = FdOf(handle);
	return fd >= 0 && fsync(fd) == 0;
}

BOOL SetEndOfFile(HANDLE handle) {
	int fd = FdOf(handle);
	return fd >= 0 && ftruncate(fd, lseek(fd, 0, SEEK_CUR)) == 0;
}

BOOL GetFileAttributesExW(const wchar_t * name, GET_FILEEX_INFO_LEVELS, void * out) {
	struct stat status;
#ifdef __ANDROID__
	std::string under;
	if (PackedPath(Utf8(name), under)) {
		const PackedFile * file = FindPacked(under);
		if (!file && !Packed().folders.count(under)) {
			SetLastError(ERROR_FILE_NOT_FOUND);
			return FALSE;
		}
		WIN32_FILE_ATTRIBUTE_DATA * data = (WIN32_FILE_ATTRIBUTE_DATA *)out;
		memset(data, 0, sizeof *data);
		data->dwFileAttributes = file ? FILE_ATTRIBUTE_ARCHIVE : FILE_ATTRIBUTE_DIRECTORY;
		data->nFileSizeLow = file ? (DWORD)file->size : 0;
		return TRUE;
	}
#endif
	if (stat(Native(name).c_str(), &status)) {
		SetLastError(ErrorOf(errno));
		return FALSE;
	}
	WIN32_FILE_ATTRIBUTE_DATA * data = (WIN32_FILE_ATTRIBUTE_DATA *)out;
	data->dwFileAttributes = S_ISDIR(status.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_ARCHIVE;
	data->ftCreationTime = data->ftLastAccessTime = data->ftLastWriteTime = FileTime(status.st_mtime, 0);
	data->nFileSizeHigh = (DWORD)((uint64_t)status.st_size >> 32);
	data->nFileSizeLow = (DWORD)status.st_size;
	return TRUE;
}

DWORD GetFileAttributesW(const wchar_t * name) {
	WIN32_FILE_ATTRIBUTE_DATA data;
	return GetFileAttributesExW(name, GetFileExInfoStandard, &data) ? data.dwFileAttributes : INVALID_FILE_ATTRIBUTES;
}

BOOL SetFileAttributesW(const wchar_t *, DWORD) { return TRUE; }

BOOL CreateDirectoryW(const wchar_t * name, SECURITY_ATTRIBUTES *) {
	std::string path = Native(name);
	while (path.size() > 1 && path.back() == '/') path.pop_back();
	if (!mkdir(path.c_str(), 0755)) return TRUE;
	SetLastError(ErrorOf(errno));
	return FALSE;
}

BOOL RemoveDirectoryW(const wchar_t * name) {
	if (!rmdir(Native(name).c_str())) return TRUE;
	SetLastError(ErrorOf(errno));
	return FALSE;
}

BOOL MoveFileExW(const wchar_t * from, const wchar_t * to, DWORD flags) {
	if (!(flags & MOVEFILE_REPLACE_EXISTING) && !access(Native(to).c_str(), F_OK)) {
		SetLastError(ERROR_ALREADY_EXISTS);
		return FALSE;
	}
	if (!rename(Native(from).c_str(), Native(to).c_str())) return TRUE;
	SetLastError(ErrorOf(errno));
	return FALSE;
}

BOOL DeleteFileW(const wchar_t * name) {
	if (!unlink(Native(name).c_str())) return TRUE;
	SetLastError(ErrorOf(errno));
	return FALSE;
}

BOOL CopyFileW(const wchar_t * from, const wchar_t * to, BOOL failIfExists) {
	int in = open(Native(from).c_str(), O_RDONLY | O_CLOEXEC);
	if (in < 0) {
		SetLastError(ErrorOf(errno));
		return FALSE;
	}
	int out = open(Native(to).c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | (failIfExists ? O_EXCL : 0), 0644);
	if (out < 0) {
		SetLastError(ErrorOf(errno));
		close(in);
		return FALSE;
	}
	char buffer[65536];
	bool ok = true;
	for (;;) {
		ssize_t got = read(in, buffer, sizeof buffer);
		if (got <= 0) {
			ok = got == 0;
			break;
		}
		if (write(out, buffer, got) != got) {
			ok = false;
			break;
		}
	}
	close(in);
	close(out);
	return ok;
}

HANDLE FindFirstFileW(const wchar_t * pattern, WIN32_FIND_DATAW * data) {
	std::string path = Utf8(pattern);
	size_t slash = path.find_last_of('/');
	std::string mask = slash == std::string::npos ? path : path.substr(slash + 1);
	std::string folder = slash == std::string::npos ? "." : slash == 0 ? "/" : path.substr(0, slash);
	if (mask == "*.*") mask = "*";
#ifdef __ANDROID__
	std::string under;
	if (PackedPath(folder, under)) {
		auto names = Packed().folders.find(under);
		Listing * listing = new Listing;
		if (names != Packed().folders.end())
			for (auto & [name, isFolder] : names->second) {
				const PackedFile * file = isFolder ? nullptr : FindPacked((under.empty() ? "" : under + "/") + Lower(name));
				if (Matches(mask.c_str(), name.c_str())) listing->entries.push_back({ name, isFolder, file ? file->size : 0, 0 });
			}
		if (listing->entries.empty()) {
			delete listing;
			SetLastError(ERROR_FILE_NOT_FOUND);
			return INVALID_HANDLE_VALUE;
		}
		Fill(data, listing->entries[listing->next++]);
		Locked locked;
		return NewHandle(listing);
	}
#endif
	std::wstring wideFolder = Wide(folder.c_str(), false);
	folder = Native(wideFolder.c_str());
	DIR * dir = opendir(folder.c_str());
	if (!dir) {
		SetLastError(ERROR_PATH_NOT_FOUND);
		return INVALID_HANDLE_VALUE;
	}
	Listing * listing = new Listing;
	while (dirent * entry = readdir(dir)) {
		if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
		if (!Matches(mask.c_str(), entry->d_name)) continue;
#ifdef __vita__
		// (the folder's listing has it all already. Asked for by name each file is some 8 ms, and the start of the game
		// lists the whole disc: 26 seconds of a black screen.) The time is only ever compared with itself.
		const SceDateTime & t = entry->d_stat.st_mtime;
		listing->entries.push_back({ entry->d_name, SCE_S_ISDIR(entry->d_stat.st_mode) != 0, (uint64_t)entry->d_stat.st_size,
			(((((t.year - 1970) * 372ll + t.month * 31 + t.day) * 24 + t.hour) * 60 + t.minute) * 60 + t.second) });
		continue;
#endif
		struct stat status;
		if (stat((folder + "/" + entry->d_name).c_str(), &status)) continue;
		listing->entries.push_back({ entry->d_name, S_ISDIR(status.st_mode), (uint64_t)status.st_size, status.st_mtime });
	}
	closedir(dir);
	if (listing->entries.empty()) {
		delete listing;
		SetLastError(ERROR_FILE_NOT_FOUND);
		return INVALID_HANDLE_VALUE;
	}
	Fill(data, listing->entries[listing->next++]);
	Locked locked;
	return NewHandle(listing);
}

BOOL FindNextFileW(HANDLE handle, WIN32_FIND_DATAW * data) {
	Locked locked;
	Listing * listing = FindKind<Listing>(handle, Object::FIND);
	if (!listing || listing->next >= listing->entries.size()) {
		locked.self->lastError = ERROR_NO_MORE_FILES;
		return FALSE;
	}
	Fill(data, listing->entries[listing->next++]);
	return TRUE;
}

BOOL FindClose(HANDLE handle) { return CloseHandle(handle); }

DWORD GetModuleFileNameA(HMODULE, char * name, DWORD size) {
	char path[4096] = "";
#ifdef __APPLE__
	// A Mac's game and launcher are Jet2.app's programs (Jet2.app/Contents/MacOS), and everything that is the player's
	// (the disc's files, the settings, the saves, the logs) is beside Jet2.app, as it is beside Jet2.exe on Windows:
	// the program's path is given as if it were there too, since its folder is what every caller wants of it
	snprintf(path, sizeof path, "%s", HostRealExecutable().c_str());
	if (char * inside = strstr(path, ".app/Contents/MacOS/")) {
		if (!strchr(inside + 20, '/')) {
			char * app = inside;
			while (app > path && app[-1] != '/') app--;
			memmove(app, inside + 20, strlen(inside + 20) + 1);
		}
	}
#elif defined(__ANDROID__)
	// the app's own folder of the shared storage, as if the program were in it: the activity sets it before it loads the
	// program (Jet2Activity.java)
	const char * home = getenv("JET2_HOME");
	snprintf(path, sizeof path, "%s/Jet2", home ? home : "/data/local/tmp");
#elif defined(__vita__)
	// The Vita has no /proc to say it, and the app's own folder takes no writes: the program is given as if it were in
	// the game's folder. (Never as nothing: callers look for the last backslash and read on from there, and a read of
	// address 4, which the emulator lets pass, ends the game on the console, before main.)
	snprintf(path, sizeof path, "ux0:/data/jet2/Jet2");
#else
	ssize_t got = readlink("/proc/self/exe", path, sizeof path - 1);
	path[got < 0 ? 0 : got] = 0;
#endif
	for (char * p = path; *p; p++) if (*p == '/') *p = '\\';
	snprintf(name, size, "%s", path);
	return (DWORD)strlen(name);
}

DWORD GetModuleFileNameW(HMODULE module, wchar_t * name, DWORD size) {
	char path[4096];
	GetModuleFileNameA(module, path, sizeof path);
	std::wstring wide = Wide(path, true);
	wcsncpy(name, wide.c_str(), size - 1);
	name[size - 1] = 0;
	return (DWORD)wcslen(name);
}

DWORD GetTempPathW(DWORD size, wchar_t * path) {
	const char * folder = getenv("TMPDIR");
	std::wstring wide = Wide(folder ? folder : "/tmp", true);
	if (wide.empty() || wide.back() != L'\\') wide += L'\\';
	wcsncpy(path, wide.c_str(), size - 1);
	path[size - 1] = 0;
	return (DWORD)wcslen(path);
}

DWORD GetEnvironmentVariableW(const wchar_t * name, wchar_t * value, DWORD size) {
	const char * found = getenv(Utf8(name).c_str());
	if (!found || !*found) return 0;
	std::wstring wide = Wide(found, false);
	if (wide.size() + 1 > size) return (DWORD)wide.size() + 1;
	wcscpy(value, wide.c_str());
	return (DWORD)wide.size();
}

BOOL SetEnvironmentVariableA(const char * name, const char * value) {
	return (value ? setenv(name, value, 1) : unsetenv(name)) == 0;
}
BOOL SetEnvironmentVariableW(const wchar_t * name, const wchar_t * value) {
	std::string n, v;
	for (; *name; name++) n += (char)*name;
	if (value) v = Utf8(value);
	return SetEnvironmentVariableA(n.c_str(), value ? v.c_str() : nullptr);
}

int WideCharToMultiByte(UINT, DWORD, const wchar_t * wide, int count, char * out, int size, const char *, BOOL *) {
	std::wstring text = count < 0 ? std::wstring(wide) : std::wstring(wide, count);
	std::string narrow;
	for (wchar_t c : text) {
		wchar_t one[2] = { c, 0 };
		narrow += c == L'\\' ? std::string("\\") : Utf8(one);
	}
	if (count < 0) narrow += '\0';
	if (!size) return (int)narrow.size();
	if ((int)narrow.size() > size) return 0;
	memcpy(out, narrow.data(), narrow.size());
	return (int)narrow.size();
}

int MultiByteToWideChar(UINT, DWORD, const char * text, int count, wchar_t * out, int size) {
	std::string narrow = count < 0 ? std::string(text) : std::string(text, count);
	std::wstring wide = Wide(narrow.c_str(), false);
	if (count < 0) wide += L'\0';
	if (!size) return (int)wide.size();
	if ((int)wide.size() > size) return 0;
	wmemcpy(out, wide.data(), wide.size());
	return (int)wide.size();
}

// ---- the rest ------------------------------------------------------------------------------------------------------------

#ifdef __vita__
void HostLogKept(void);   // host/log.cpp
void ExitProcess(UINT code) {
	HostLog("exit %u, from %p", code, __builtin_return_address(0));
	HostLogKept();
	_exit((int)code);
}
#else
void ExitProcess(UINT code) { _exit((int)code); }
#endif
BOOL TerminateProcess(HANDLE, UINT code) { _exit((int)code); }
void OutputDebugStringA(const char * text) { fputs(text, stderr); }
BOOL MessageBeep(UINT) { return TRUE; }

BOOL SetRect(RECT * rect, int left, int top, int right, int bottom) {
	*rect = { left, top, right, bottom };
	return TRUE;
}
BOOL CopyRect(RECT * to, const RECT * from) {
	*to = *from;
	return TRUE;
}
BOOL OffsetRect(RECT * rect, int dx, int dy) {
	rect->left += dx, rect->right += dx, rect->top += dy, rect->bottom += dy;
	return TRUE;
}
BOOL PtInRect(const RECT * rect, POINT point) {
	return point.x >= rect->left && point.x < rect->right && point.y >= rect->top && point.y < rect->bottom;
}

int lstrlenA(const char * text) { return text ? (int)strlen(text) : 0; }
char * lstrcpyA(char * to, const char * from) { return strcpy(to, from); }
char * lstrcatA(char * to, const char * from) { return strcat(to, from); }
int lstrcmpA(const char * a, const char * b) { return strcmp(a, b); }
int lstrcmpiA(const char * a, const char * b) { return strcasecmp(a, b); }

int wvsprintfA(char * out, const char * format, va_list arguments) { return vsprintf(out, Format(format).c_str(), arguments); }
int wsprintfA(char * out, const char * format, ...) {
	va_list arguments;
	va_start(arguments, format);
	int count = wvsprintfA(out, format, arguments);
	va_end(arguments);
	return count;
}

// The game's sprintf and vsprintf (x64/include/posix.h names them so), with Windows' formats
int game_vsprintf(char * out, const char * format, va_list arguments) { return vsprintf(out, Format(format).c_str(), arguments); }
int game_sprintf(char * out, const char * format, ...) {
	va_list arguments;
	va_start(arguments, format);
	int count = game_vsprintf(out, format, arguments);
	va_end(arguments);
	return count;
}

// ldiv, of the game's 32-bit long
struct game_ldiv_t { int quot, rem; };
struct game_ldiv_t game_ldiv(int numerator, int denominator) { return { numerator / denominator, numerator % denominator }; }

char * _gcvt(double value, int digits, char * text) {
	sprintf(text, "%.*g", digits, value);
	return text;
}

}

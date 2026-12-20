// <windows.h> for the systems that are not Windows: the types, constants and functions of Windows that the game and
// the host's shared units use, declared here and defined in host/posix (kernel.cpp, memory.cpp) on what every other
// system has, POSIX threads and files.
//
// The game was written for the Xbox's own cut of these functions and calls them by their names; the host's units
// call them too. The widths are Windows': a DWORD and a LONG are 32 bits, which a long of these systems is not. A
// wide character is the system's here (32 bits), since the host's wide strings are paths and nothing else: a path
// goes in and out with backslashes, as the host's units write them, and is the system's own inside.
#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef unsigned char BYTE, UCHAR, BOOLEAN;
typedef unsigned short WORD, USHORT;
typedef unsigned int DWORD, ULONG, UINT, UINT32;
typedef int LONG, INT, BOOL, HRESULT, INT32;
typedef short SHORT;
typedef char CHAR;
typedef wchar_t WCHAR;
typedef float FLOAT;
typedef long long LONGLONG, LONG64, INT64;
typedef unsigned long long ULONGLONG, DWORD64, ULONG64, UINT64, DWORDLONG;
typedef uintptr_t ULONG_PTR, DWORD_PTR, UINT_PTR, SIZE_T, WPARAM;
typedef intptr_t LONG_PTR, INT_PTR, SSIZE_T, LPARAM, LRESULT;
typedef void * HANDLE, * HWND, * HMODULE, * HINSTANCE, * HMONITOR, * HICON, * HCURSOR, * HKEY, * HGLOBAL, * HLOCAL;
typedef void * LPVOID, * PVOID;
typedef const void * LPCVOID;
typedef char * LPSTR;
typedef const char * LPCSTR;
typedef wchar_t * LPWSTR;
typedef const wchar_t * LPCWSTR;
typedef BYTE * LPBYTE, * PBYTE;
typedef DWORD * LPDWORD, * PDWORD;
typedef LONG * LPLONG, * PLONG;
typedef WORD ATOM;
typedef DWORD COLORREF;
#define VOID void
#define CONST const

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#define MB_OK 0
#if defined(__x86_64__)
#define YieldProcessor() __builtin_ia32_pause()
#else
#define YieldProcessor() __asm__ __volatile__("yield")
#endif
#define WINAPI
#define CALLBACK
#define APIENTRY
#define MAX_PATH 260
#define INFINITE 0xFFFFFFFFu
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
#define INVALID_FILE_SIZE 0xFFFFFFFFu
#define INVALID_SET_FILE_POINTER 0xFFFFFFFFu

#define S_OK 0
#define S_FALSE 1
#define E_FAIL ((HRESULT)0x80004005)
#define E_OUTOFMEMORY ((HRESULT)0x8007000E)
#define E_INVALIDARG ((HRESULT)0x80070057)
#define E_NOTIMPL ((HRESULT)0x80004001)
#define E_NOINTERFACE ((HRESULT)0x80004002)
#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define FAILED(hr) ((HRESULT)(hr) < 0)

#define LOWORD(v) ((WORD)((DWORD_PTR)(v) & 0xFFFF))
#define HIWORD(v) ((WORD)(((DWORD_PTR)(v) >> 16) & 0xFFFF))
#define LOBYTE(v) ((BYTE)((DWORD_PTR)(v) & 0xFF))
#define HIBYTE(v) ((BYTE)(((DWORD_PTR)(v) >> 8) & 0xFF))
#define MAKEWORD(low, high) ((WORD)(((BYTE)(low)) | ((WORD)((BYTE)(high))) << 8))
#define MAKELONG(low, high) ((LONG)(((WORD)(low)) | ((DWORD)((WORD)(high))) << 16))
#define ZeroMemory(to, bytes) memset((to), 0, (bytes))
#define CopyMemory(to, from, bytes) memcpy((to), (from), (bytes))
#define ARRAYSIZE(a) (sizeof(a) / sizeof((a)[0]))
#define UNREFERENCED_PARAMETER(p) ((void)(p))

// errors (GetLastError)
#define ERROR_SUCCESS 0
#define NO_ERROR 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_ENOUGH_MEMORY 8
#define ERROR_NO_MORE_FILES 18
#define ERROR_HANDLE_EOF 38
#define ERROR_FILE_EXISTS 80
#define ERROR_INVALID_PARAMETER 87
#define ERROR_ALREADY_EXISTS 183
#define ERROR_IO_INCOMPLETE 996
#define ERROR_IO_PENDING 997
#define ERROR_DEVICE_NOT_CONNECTED 1167
#define STATUS_PENDING 0x103

// waits
#define WAIT_OBJECT_0 0u
#define WAIT_ABANDONED 0x80u
#define WAIT_IO_COMPLETION 0xC0u
#define WAIT_TIMEOUT 258u
#define WAIT_FAILED 0xFFFFFFFFu
#define STILL_ACTIVE 259u
#define MAXIMUM_WAIT_OBJECTS 64

// files
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_ATTRIBUTE_READONLY 0x1
#define FILE_ATTRIBUTE_HIDDEN 0x2
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_ARCHIVE 0x20
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_FLAG_WRITE_THROUGH 0x80000000u
#define FILE_FLAG_OVERLAPPED 0x40000000u
#define FILE_FLAG_NO_BUFFERING 0x20000000u
#define FILE_FLAG_RANDOM_ACCESS 0x10000000u
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000u
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define CP_ACP 0
#define CP_UTF8 65001

// memory
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_DECOMMIT 0x4000
#define MEM_RELEASE 0x8000
#define MEM_FREE 0x10000
#define MEM_TOP_DOWN 0x100000
#define MEM_WRITE_WATCH 0x200000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_EXECUTE_READWRITE 0x40
#define WRITE_WATCH_FLAG_RESET 1
#define HEAP_ZERO_MEMORY 8

// threads
#define CREATE_SUSPENDED 4
#define THREAD_PRIORITY_LOWEST (-2)
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define THREAD_PRIORITY_IDLE (-15)
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#define TIMER_ALL_ACCESS 0x1F0003
#define DUPLICATE_SAME_ACCESS 2

#pragma pack(push, 8)

typedef union _LARGE_INTEGER {
	struct { DWORD LowPart; LONG HighPart; };
	struct { DWORD LowPart; LONG HighPart; } u;
	LONGLONG QuadPart;
} LARGE_INTEGER;
typedef union _ULARGE_INTEGER {
	struct { DWORD LowPart; DWORD HighPart; };
	struct { DWORD LowPart; DWORD HighPart; } u;
	ULONGLONG QuadPart;
} ULARGE_INTEGER;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct _SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct _OVERLAPPED {
	ULONG_PTR Internal, InternalHigh;
	DWORD Offset, OffsetHigh;
	HANDLE hEvent;
} OVERLAPPED;
typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; void * lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;
typedef struct tagRECT { LONG left, top, right, bottom; } RECT;
typedef struct tagPOINT { LONG x, y; } POINT;
typedef struct _GUID { DWORD Data1; WORD Data2, Data3; BYTE Data4[8]; } GUID;

// The game's units lay a critical section out as the XDK's headers do, six words: the first is where the lock is
// kept (kernel.cpp), the rest is the game's to leave alone.
typedef struct _RTL_CRITICAL_SECTION {
	void * lock;
	ULONG_PTR unused[3];
	LONG LockCount, RecursionCount;
	HANDLE OwningThread;
} CRITICAL_SECTION, RTL_CRITICAL_SECTION;

// The host's own locks: a lock that many may hold to read is one that one holds here
typedef struct _SRWLOCK { void * lock; } SRWLOCK;
typedef struct _CONDITION_VARIABLE { void * condition; } CONDITION_VARIABLE;
#define SRWLOCK_INIT { nullptr }
#define CONDITION_VARIABLE_INIT { nullptr }

typedef struct _WIN32_FIND_DATAA {
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
	CHAR cFileName[MAX_PATH];
	CHAR cAlternateFileName[14];
} WIN32_FIND_DATAA;
typedef struct _WIN32_FIND_DATAW {
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
	WCHAR cFileName[MAX_PATH];
	WCHAR cAlternateFileName[14];
} WIN32_FIND_DATAW;
typedef struct _WIN32_FILE_ATTRIBUTE_DATA {
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA;
typedef enum { GetFileExInfoStandard } GET_FILEEX_INFO_LEVELS;
typedef struct _MEMORY_BASIC_INFORMATION {
	void * BaseAddress, * AllocationBase;
	DWORD AllocationProtect;
	SIZE_T RegionSize;
	DWORD State, Protect, Type;
} MEMORY_BASIC_INFORMATION;
typedef struct _SYSTEM_INFO {
	DWORD dwPageSize;
	void * lpMinimumApplicationAddress, * lpMaximumApplicationAddress;
	DWORD_PTR dwActiveProcessorMask;
	DWORD dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity;
	WORD wProcessorLevel, wProcessorRevision;
} SYSTEM_INFO;

#pragma pack(pop)

// a BMP file's two headers
#pragma pack(push, 2)
typedef struct tagBITMAPFILEHEADER { WORD bfType; DWORD bfSize; WORD bfReserved1, bfReserved2; DWORD bfOffBits; } BITMAPFILEHEADER;
#pragma pack(pop)
typedef struct tagBITMAPINFOHEADER {
	DWORD biSize;
	LONG biWidth, biHeight;
	WORD biPlanes, biBitCount;
	DWORD biCompression, biSizeImage;
	LONG biXPelsPerMeter, biYPelsPerMeter;
	DWORD biClrUsed, biClrImportant;
} BITMAPINFOHEADER;
#define BI_RGB 0

typedef DWORD (* LPTHREAD_START_ROUTINE)(void * parameter);
typedef LPTHREAD_START_ROUTINE PTHREAD_START_ROUTINE;
typedef void (* PAPCFUNC)(ULONG_PTR parameter);
typedef void (* LPOVERLAPPED_COMPLETION_ROUTINE)(DWORD error, DWORD bytes, OVERLAPPED * overlapped);

#ifdef __cplusplus
extern "C" {
#endif

// handles
BOOL CloseHandle(HANDLE handle);
BOOL DuplicateHandle(HANDLE fromProcess, HANDLE from, HANDLE toProcess, HANDLE * to, DWORD access, BOOL inherit, DWORD options);
DWORD GetLastError(void);
void SetLastError(DWORD error);

// threads and waits
HANDLE KernelCreateThread(SECURITY_ATTRIBUTES * security, SIZE_T stack, LPTHREAD_START_ROUTINE routine, void * parameter, DWORD flags, DWORD * id);
void ExitThread(DWORD code);
BOOL GetExitCodeThread(HANDLE thread, DWORD * code);
HANDLE GetCurrentThread(void);
HANDLE GetCurrentProcess(void);
DWORD GetCurrentThreadId(void);
DWORD GetCurrentProcessId(void);
DWORD GetThreadId(HANDLE thread);
DWORD SuspendThread(HANDLE thread);
DWORD ResumeThread(HANDLE thread);
BOOL SetThreadPriority(HANDLE thread, int priority);
int GetThreadPriority(HANDLE thread);
BOOL SetThreadPriorityBoost(HANDLE thread, BOOL disable);
BOOL QueryThreadCycleTime(HANDLE thread, ULONG64 * cycles);
DWORD QueueUserAPC(PAPCFUNC routine, HANDLE thread, ULONG_PTR parameter);
void Sleep(DWORD milliseconds);
DWORD SleepEx(DWORD milliseconds, BOOL alertable);
BOOL SwitchToThread(void);
HANDLE CreateEventA(SECURITY_ATTRIBUTES * security, BOOL manual, BOOL signaled, const char * name);
HANDLE CreateEventW(SECURITY_ATTRIBUTES * security, BOOL manual, BOOL signaled, const wchar_t * name);
BOOL SetEvent(HANDLE event);
BOOL ResetEvent(HANDLE event);
HANDLE CreateWaitableTimerExW(SECURITY_ATTRIBUTES * security, const wchar_t * name, DWORD flags, DWORD access);
BOOL SetWaitableTimer(HANDLE timer, const LARGE_INTEGER * due, LONG period, void * routine, void * argument, BOOL resume);
DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds);
DWORD WaitForSingleObjectEx(HANDLE handle, DWORD milliseconds, BOOL alertable);
DWORD WaitForMultipleObjects(DWORD count, const HANDLE * handles, BOOL all, DWORD milliseconds);
DWORD WaitForMultipleObjectsEx(DWORD count, const HANDLE * handles, BOOL all, DWORD milliseconds, BOOL alertable);
void InitializeCriticalSection(CRITICAL_SECTION * section);
void EnterCriticalSection(CRITICAL_SECTION * section);
void LeaveCriticalSection(CRITICAL_SECTION * section);
void DeleteCriticalSection(CRITICAL_SECTION * section);
void AcquireSRWLockExclusive(SRWLOCK * lock);
void ReleaseSRWLockExclusive(SRWLOCK * lock);
void AcquireSRWLockShared(SRWLOCK * lock);
void ReleaseSRWLockShared(SRWLOCK * lock);
BOOL SleepConditionVariableSRW(CONDITION_VARIABLE * condition, SRWLOCK * lock, DWORD milliseconds, ULONG flags);
void WakeConditionVariable(CONDITION_VARIABLE * condition);
void WakeAllConditionVariable(CONDITION_VARIABLE * condition);

// time
DWORD GetTickCount(void);
ULONGLONG GetTickCount64(void);
BOOL QueryPerformanceCounter(LARGE_INTEGER * count);
BOOL QueryPerformanceFrequency(LARGE_INTEGER * frequency);
void GetLocalTime(SYSTEMTIME * time);
void GetSystemTimeAsFileTime(FILETIME * time);

// files: a path is Windows' in and out, with backslashes
HANDLE CreateFileW(const wchar_t * name, DWORD access, DWORD share, SECURITY_ATTRIBUTES * security, DWORD disposition, DWORD flags, HANDLE model);
BOOL KernelReadFile(HANDLE file, void * buffer, DWORD bytes, DWORD * done, OVERLAPPED * overlapped);
BOOL KernelWriteFile(HANDLE file, const void * buffer, DWORD bytes, DWORD * done, OVERLAPPED * overlapped);
BOOL ReadFileEx(HANDLE file, void * buffer, DWORD bytes, OVERLAPPED * overlapped, LPOVERLAPPED_COMPLETION_ROUTINE routine);
BOOL GetOverlappedResult(HANDLE file, OVERLAPPED * overlapped, DWORD * bytes, BOOL wait);
DWORD SetFilePointer(HANDLE file, LONG distance, LONG * high, DWORD method);
BOOL SetFilePointerEx(HANDLE file, LARGE_INTEGER distance, LARGE_INTEGER * now, DWORD method);
DWORD GetFileSize(HANDLE file, DWORD * high);
BOOL GetFileSizeEx(HANDLE file, LARGE_INTEGER * size);
BOOL FlushFileBuffers(HANDLE file);
BOOL SetEndOfFile(HANDLE file);
DWORD GetFileAttributesW(const wchar_t * name);
BOOL GetFileAttributesExW(const wchar_t * name, GET_FILEEX_INFO_LEVELS level, void * data);
BOOL SetFileAttributesW(const wchar_t * name, DWORD attributes);
BOOL CreateDirectoryW(const wchar_t * name, SECURITY_ATTRIBUTES * security);
BOOL RemoveDirectoryW(const wchar_t * name);
BOOL DeleteFileW(const wchar_t * name);
#define MOVEFILE_REPLACE_EXISTING 1   // (the file that is there gives way: rename's own way)
BOOL MoveFileExW(const wchar_t * from, const wchar_t * to, DWORD flags);
BOOL CopyFileW(const wchar_t * from, const wchar_t * to, BOOL failIfExists);
HANDLE FindFirstFileW(const wchar_t * pattern, WIN32_FIND_DATAW * data);
BOOL FindNextFileW(HANDLE find, WIN32_FIND_DATAW * data);
BOOL FindClose(HANDLE find);
DWORD GetModuleFileNameW(HMODULE module, wchar_t * name, DWORD size);
DWORD GetModuleFileNameA(HMODULE module, char * name, DWORD size);
DWORD GetTempPathW(DWORD size, wchar_t * path);
DWORD GetEnvironmentVariableW(const wchar_t * name, wchar_t * value, DWORD size);
BOOL SetEnvironmentVariableW(const wchar_t * name, const wchar_t * value);
BOOL SetEnvironmentVariableA(const char * name, const char * value);
int WideCharToMultiByte(UINT page, DWORD flags, const wchar_t * wide, int count, char * out, int size, const char * unused, BOOL * used);
int MultiByteToWideChar(UINT page, DWORD flags, const char * text, int count, wchar_t * out, int size);

// memory (memory.cpp)
void * KernelVirtualAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect);
BOOL KernelVirtualFree(void * address, SIZE_T bytes, DWORD type);
BOOL VirtualProtect(void * address, SIZE_T bytes, DWORD protect, DWORD * old);
SIZE_T VirtualQuery(const void * address, MEMORY_BASIC_INFORMATION * information, SIZE_T size);
UINT GetWriteWatch(DWORD flags, void * base, SIZE_T bytes, void ** addresses, ULONG_PTR * count, ULONG * granularity);
BOOL IsBadReadPtr(const void * address, UINT_PTR bytes);
HANDLE GetProcessHeap(void);
void * KernelHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes);
BOOL KernelHeapFree(HANDLE heap, DWORD flags, void * block);
BOOL HeapDestroy(HANDLE heap);
void GetSystemInfo(SYSTEM_INFO * information);

// the window's, defined with the window (posix/window.cpp)
BOOL SetWindowTextA(HWND window, const char * text);
SHORT GetKeyState(int key);
SHORT GetAsyncKeyState(int key);

// the rest
void ExitProcess(UINT code);
BOOL TerminateProcess(HANDLE process, UINT code);
void OutputDebugStringA(const char * text);
BOOL MessageBeep(UINT type);
BOOL SetRect(RECT * rect, int left, int top, int right, int bottom);
BOOL CopyRect(RECT * to, const RECT * from);
BOOL OffsetRect(RECT * rect, int dx, int dy);
BOOL PtInRect(const RECT * rect, POINT point);
int lstrlenA(const char * text);
char * lstrcpyA(char * to, const char * from);
char * lstrcatA(char * to, const char * from);
int lstrcmpA(const char * a, const char * b);
int lstrcmpiA(const char * a, const char * b);
int wsprintfA(char * out, const char * format, ...);
int wvsprintfA(char * out, const char * format, va_list arguments);
char * _gcvt(double value, int digits, char * text);

#ifdef __cplusplus
}
#endif

// Seven of these functions the game calls by their own names and gets the host's versions of (xapi_names.cpp,
// which sees no header: the game's files have Xbox paths, its memory is the arena's). To the host's units, which
// mean the function itself, the names are these.
#define CreateThread KernelCreateThread
#define ReadFile KernelReadFile
#define WriteFile KernelWriteFile
#define VirtualAlloc KernelVirtualAlloc
#define VirtualFree KernelVirtualFree
#define HeapAlloc KernelHeapAlloc
#define HeapFree KernelHeapFree

static inline LONG InterlockedIncrement(LONG volatile * value) { return __sync_add_and_fetch(value, 1); }
static inline LONG InterlockedDecrement(LONG volatile * value) { return __sync_sub_and_fetch(value, 1); }
static inline LONG InterlockedExchange(LONG volatile * value, LONG to) { return __atomic_exchange_n(value, to, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedExchangeAdd(LONG volatile * value, LONG by) { return __sync_fetch_and_add(value, by); }
static inline LONG InterlockedCompareExchange(LONG volatile * value, LONG to, LONG from) { return __sync_val_compare_and_swap(value, from, to); }
static inline LONG64 InterlockedIncrement64(LONG64 volatile * value) { return __sync_add_and_fetch(value, 1); }
static inline LONG64 InterlockedExchangeAdd64(LONG64 volatile * value, LONG64 by) { return __sync_fetch_and_add(value, by); }

#ifdef __cplusplus
#include <stdio.h>
#include <string>
// A path of Windows' as this system's: slashes, and each name as its folder has it whatever its case (kernel.cpp)
std::string HostNativePath(const wchar_t * name);
std::string HostRealExecutable();   // the program's own file (kernel.cpp)
FILE * _wfopen(const wchar_t * name, const wchar_t * mode);
// MSVC's checked forms, for an array
template <size_t N, class... Arguments> int swprintf_s(wchar_t (& to)[N], const wchar_t * format, Arguments... arguments) {
	return swprintf(to, N, format, arguments...);
}
template <size_t N> int wcscat_s(wchar_t (& to)[N], const wchar_t * from) {
	wcsncat(to, from, N - 1 - wcslen(to));
	return 0;
}
template <size_t N> int wcsncpy_s(wchar_t (& to)[N], const wchar_t * from, size_t count) {
	size_t n = count < N - 1 ? count : N - 1;
	wcsncpy(to, from, n);
	to[n] = 0;
	return 0;
}
// A PNG file, for the units that go through the Windows Imaging Component on Windows (png.cpp): pixels are BGRA,
// or BGR without alpha
bool HostPngLoad(const wchar_t * path, uint32_t ** bgra, UINT * width, UINT * height);   // *bgra is freed with free
bool HostPngSave(const wchar_t * path, const void * pixels, UINT width, UINT height, bool alpha);
#endif
#ifdef __cplusplus
extern "C" char ** environ;
#else
extern char ** environ;
#endif
#define _environ environ

// MSVC's names of the C library's
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _strdup strdup
#define _alloca __builtin_alloca
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#define __debugbreak() __builtin_trap()
#define _wtoi(text) ((int)wcstol((text), nullptr, 10))
#define _getpid getpid
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#include <strings.h>
#include <winuser.h>

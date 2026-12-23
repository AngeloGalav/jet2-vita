// The Win32 names whose paths are Xbox paths. This unit does not see windows.h, whose declarations are imports: the
// game's references bind to these definitions, which hand over to files.cpp.
#include <stddef.h>
extern "C" {

void * __stdcall HostCreateFile(const char *, unsigned, unsigned, void *, unsigned, unsigned, void *);
void * __stdcall HostFindFirstFile(const char *, void *);
int __stdcall HostCreateDirectory(const char *, void *);
int __stdcall HostReadFile(void *, void *, unsigned, unsigned *, void *);
int __stdcall HostWriteFile(void *, const void *, unsigned, unsigned *, void *);
int __stdcall HostDeleteFile(const char *);
int __stdcall HostCopyFile(const char *, const char *, int);
int __stdcall HostSetFileAttributes(const char *, unsigned);
int __stdcall HostGetDiskFreeSpaceEx(const char *, void *, void *, void *);
void * __stdcall HostCreateThread(void *, unsigned, void *, void *, unsigned, unsigned *);
unsigned __stdcall HostInputGetState(void *, void *);
unsigned __stdcall HostInputGetCapabilities(void *, void *);
unsigned __stdcall HostInputSetState(void *, void *);
void * __stdcall HostVirtualAlloc(void *, size_t, unsigned, unsigned);
int __stdcall HostVirtualFree(void *, size_t, unsigned);
void * __stdcall HostHeapAlloc(void *, unsigned, unsigned);
int __stdcall HostHeapFree(void *, unsigned, void *);

// The game's large blocks are write-watched (watch.cpp), so its textures are hashed only when written.
void * __stdcall VirtualAlloc(void * address, size_t bytes, unsigned type, unsigned protect) {
	return HostVirtualAlloc(address, bytes, type, protect);
}
int __stdcall VirtualFree(void * address, size_t bytes, unsigned type) { return HostVirtualFree(address, bytes, type); }
void * __stdcall HeapAlloc(void * heap, unsigned flags, unsigned bytes) { return HostHeapAlloc(heap, flags, bytes); }
int __stdcall HeapFree(void * heap, unsigned flags, void * p) { return HostHeapFree(heap, flags, p); }
// The game's other allocations of Windows' heaps are the host's too, so they are above 4 GB (host/lowmem.cpp)
// (the XDK's SIZE_T is 32 bits: a 64-bit parameter here would be read off an even register pair the callers,
// compiled against the XDK's own headers, never fill — they leave the size in the odd one and the pair reads garbage)
void * __stdcall GlobalAlloc(unsigned flags, unsigned bytes) { return HostHeapAlloc(nullptr, 0, bytes); }
void * __stdcall LocalFree(void * p) { HostHeapFree(nullptr, 0, p); return nullptr; }
void * __stdcall RtlAllocateHeap(void * heap, unsigned flags, unsigned bytes) { return HostHeapAlloc(heap, flags, bytes); }
unsigned char __stdcall RtlFreeHeap(void * heap, unsigned flags, void * p) { return (unsigned char)HostHeapFree(heap, flags, p); }

void * __stdcall CreateThread(void * security, unsigned stack, void * routine, void * parameter, unsigned flags,
                              unsigned * id) {
	return HostCreateThread(security, stack, routine, parameter, flags, id);
}

unsigned __stdcall XInputGetState(void * device, void * state) { return HostInputGetState(device, state); }
unsigned __stdcall XInputGetCapabilities(void * device, void * out) { return HostInputGetCapabilities(device, out); }
unsigned __stdcall XInputSetState(void * device, void * feedback) { return HostInputSetState(device, feedback); }

void * __stdcall CreateFileA(const char * name, unsigned access, unsigned share, void * security,
                             unsigned disposition, unsigned flags, void * model) {
	return HostCreateFile(name, access, share, security, disposition, flags, model);
}
int __stdcall ReadFile(void * file, void * buffer, unsigned bytes, unsigned * done, void * overlapped) {
	return HostReadFile(file, buffer, bytes, done, overlapped);
}
int __stdcall WriteFile(void * file, const void * buffer, unsigned bytes, unsigned * done, void * overlapped) {
	return HostWriteFile(file, buffer, bytes, done, overlapped);
}
void * __stdcall FindFirstFileA(const char * name, void * data) { return HostFindFirstFile(name, data); }
int __stdcall CreateDirectoryA(const char * name, void * security) { return HostCreateDirectory(name, security); }
int __stdcall DeleteFileA(const char * name) { return HostDeleteFile(name); }
int __stdcall CopyFileA(const char * from, const char * to, int keep) { return HostCopyFile(from, to, keep); }
int __stdcall SetFileAttributesA(const char * name, unsigned attributes) { return HostSetFileAttributes(name, attributes); }
int __stdcall GetDiskFreeSpaceExA(const char * name, void * a, void * b, void * c) { return HostGetDiskFreeSpaceEx(name, a, b, c); }

}

// The Win32 names whose paths are Xbox paths. This unit does not see windows.h, whose declarations are imports: the
// game's references bind to these definitions, which hand over to files.cpp.
extern "C" {

void * __stdcall HostCreateFile(const char *, unsigned long, unsigned long, void *, unsigned long, unsigned long, void *);
void * __stdcall HostFindFirstFile(const char *, void *);
int __stdcall HostCreateDirectory(const char *, void *);
int __stdcall HostReadFile(void *, void *, unsigned long, unsigned long *, void *);
int __stdcall HostWriteFile(void *, const void *, unsigned long, unsigned long *, void *);
int __stdcall HostDeleteFile(const char *);
int __stdcall HostCopyFile(const char *, const char *, int);
int __stdcall HostSetFileAttributes(const char *, unsigned long);
int __stdcall HostGetDiskFreeSpaceEx(const char *, void *, void *, void *);
void * __stdcall HostCreateThread(void *, unsigned long, void *, void *, unsigned long, unsigned long *);
unsigned long __stdcall HostInputGetState(void *, void *);
unsigned long __stdcall HostInputGetCapabilities(void *, void *);
unsigned long __stdcall HostInputSetState(void *, void *);
void * __stdcall HostVirtualAlloc(void *, unsigned long, unsigned long, unsigned long);
int __stdcall HostVirtualFree(void *, unsigned long, unsigned long);
void * __stdcall HostHeapAlloc(void *, unsigned long, unsigned long);
int __stdcall HostHeapFree(void *, unsigned long, void *);

// The game's large blocks are write-watched (watch.cpp), so its textures are hashed only when written.
void * __stdcall VirtualAlloc(void * address, unsigned long bytes, unsigned long type, unsigned long protect) {
	return HostVirtualAlloc(address, bytes, type, protect);
}
int __stdcall VirtualFree(void * address, unsigned long bytes, unsigned long type) { return HostVirtualFree(address, bytes, type); }
void * __stdcall HeapAlloc(void * heap, unsigned long flags, unsigned long bytes) { return HostHeapAlloc(heap, flags, bytes); }
int __stdcall HeapFree(void * heap, unsigned long flags, void * p) { return HostHeapFree(heap, flags, p); }
#ifdef _WIN64
// The game's other allocations of Windows' heaps are the host's too, so they are below 2 GB (host/lowmem.cpp)
void * __stdcall GlobalAlloc(unsigned flags, unsigned long long bytes) { return HostHeapAlloc(nullptr, 0, (unsigned long)bytes); }
void * __stdcall LocalFree(void * p) { HostHeapFree(nullptr, 0, p); return nullptr; }
void * __stdcall RtlAllocateHeap(void * heap, unsigned long flags, unsigned long long bytes) { return HostHeapAlloc(heap, flags, (unsigned long)bytes); }
unsigned char __stdcall RtlFreeHeap(void * heap, unsigned long flags, void * p) { return (unsigned char)HostHeapFree(heap, flags, p); }
#endif

void * __stdcall CreateThread(void * security, unsigned long stack, void * routine, void * parameter, unsigned long flags,
                              unsigned long * id) {
	return HostCreateThread(security, stack, routine, parameter, flags, id);
}

unsigned long __stdcall XInputGetState(void * device, void * state) { return HostInputGetState(device, state); }
unsigned long __stdcall XInputGetCapabilities(void * device, void * out) { return HostInputGetCapabilities(device, out); }
unsigned long __stdcall XInputSetState(void * device, void * feedback) { return HostInputSetState(device, feedback); }

void * __stdcall CreateFileA(const char * name, unsigned long access, unsigned long share, void * security,
                             unsigned long disposition, unsigned long flags, void * model) {
	return HostCreateFile(name, access, share, security, disposition, flags, model);
}
int __stdcall ReadFile(void * file, void * buffer, unsigned long bytes, unsigned long * done, void * overlapped) {
	return HostReadFile(file, buffer, bytes, done, overlapped);
}
int __stdcall WriteFile(void * file, const void * buffer, unsigned long bytes, unsigned long * done, void * overlapped) {
	return HostWriteFile(file, buffer, bytes, done, overlapped);
}
void * __stdcall FindFirstFileA(const char * name, void * data) { return HostFindFirstFile(name, data); }
int __stdcall CreateDirectoryA(const char * name, void * security) { return HostCreateDirectory(name, security); }
int __stdcall DeleteFileA(const char * name) { return HostDeleteFile(name); }
int __stdcall CopyFileA(const char * from, const char * to, int keep) { return HostCopyFile(from, to, keep); }
int __stdcall SetFileAttributesA(const char * name, unsigned long attributes) { return HostSetFileAttributes(name, attributes); }
int __stdcall GetDiskFreeSpaceExA(const char * name, void * a, void * b, void * c) { return HostGetDiskFreeSpaceEx(name, a, b, c); }

}

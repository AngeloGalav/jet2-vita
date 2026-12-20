// The names of files as this system's own calls have them, and SDL's: UTF-8, and the system's slashes. The game's and
// the host's names are Windows' (wide, with backslashes).
#pragma once
#include <windows.h>
#include <string>
#ifdef _WIN32
inline std::string HostNativePath(const wchar_t * name) {
	int bytes = WideCharToMultiByte(CP_UTF8, 0, name, -1, nullptr, 0, nullptr, nullptr);
	std::string text(bytes > 0 ? bytes - 1 : 0, '\0');
	if (!text.empty()) WideCharToMultiByte(CP_UTF8, 0, name, -1, text.data(), bytes, nullptr, nullptr);
	return text;
}
// The program's own file
inline std::string HostRealExecutable() {
	wchar_t path[MAX_PATH] = L"";
	GetModuleFileNameW(nullptr, path, MAX_PATH);
	return HostNativePath(path);
}
#endif
// (posix/kernel.cpp has both for the others, and posix/windows.h their declarations)

// The folder the program's own file is in, with the slash at its end: where the libraries it loads are
inline std::string HostProgramFolder() {
	std::string path = HostRealExecutable();
	return path.substr(0, path.find_last_of("/\\") + 1);
}

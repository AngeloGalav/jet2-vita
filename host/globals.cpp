// The data the XDK's inline functions and the game write directly, and the three functions of critical sections
// the game calls by the kernel's names. On every system alike, but for the names a system's compiler gives them.
#include <windows.h>
#include "state.h"   // these are the game's, saved with it (host/rollback.cpp)

extern "C" {

void HostEnterCriticalSection(CRITICAL_SECTION * section);   // files.cpp
void HostInitializeCriticalSection(CRITICAL_SECTION * section);
void HostLeaveCriticalSection(CRITICAL_SECTION * section);

// the deferred render states are the render states from D3DRS_FOGENABLE on, right after the first 82
alignas(16) DWORD D3D__RenderState[82 + 64];
alignas(16) DWORD D3D__TextureState[128];
DWORD D3D__DirtyFlags;
DWORD * D3D__IndexData;

void RtlEnterCriticalSection(CRITICAL_SECTION * section) { HostEnterCriticalSection(section); }
void RtlInitializeCriticalSection(CRITICAL_SECTION * section) { HostInitializeCriticalSection(section); }
void RtlLeaveCriticalSection(CRITICAL_SECTION * section) { HostLeaveCriticalSection(section); }
#ifdef _WIN32
// The XDK's headers have the game call them through the kernel's imports, which are these: not Windows' own, whose
// critical sections are not the game's
void (*__imp_RtlEnterCriticalSection)(CRITICAL_SECTION *) = HostEnterCriticalSection;
void (*__imp_RtlInitializeCriticalSection)(CRITICAL_SECTION *) = HostInitializeCriticalSection;
void (*__imp_RtlLeaveCriticalSection)(CRITICAL_SECTION *) = HostLeaveCriticalSection;
#endif

}

// The pads' input (JSRF/Input/PadHost.cpp, x64/edits.py HOOKS): g_inputs[4] is read, as the active pad's, which
// comes right after the array (Inputs is 0x40 bytes). The two are laid out here by hand, one after the other, by the
// names the game's units know them by: Windows' C++ names, Mach-O's with _ before them.
#if defined(_WIN32)
#define DATA_SECTION ".section gdata,\"dw\""
#define INPUTS "\"?g_inputs@@3PAUInputs@@A\""
#define ACTIVE "\"?g_activeControllerInput_MAYBE@@3UInputs@@A\""
#elif defined(__APPLE__)
#define DATA_SECTION ".section __DATA,__gdata"
#define INPUTS "_g_inputs"
#define ACTIVE "_g_activeControllerInput_MAYBE"
#else
#define DATA_SECTION ".section gdata,\"aw\""
#define INPUTS "g_inputs"
#define ACTIVE "g_activeControllerInput_MAYBE"
#endif
__asm__("\t" DATA_SECTION R"(
	.balign 16
	.globl )" INPUTS R"(
)" INPUTS R"(:
	.zero 256
	.globl )" ACTIVE R"(
)" ACTIVE R"(:
	.zero 64
	.text
)");

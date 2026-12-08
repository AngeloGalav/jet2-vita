// The data the XDK's inline functions and the game write directly, and the three functions of critical sections
// the game calls by the kernel's names (globals.asm on Windows).
#include <windows.h>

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

}

// The pads' input (JSRF/Input/PadHost.cpp, x64/edits.py HOOKS): g_inputs[4] is read, as the active pad's, which
// comes right after the array (Inputs is 0x40 bytes). The two are laid out here by hand, one after the other.
__asm__(R"(
	.data
	.balign 16
	.globl g_inputs
g_inputs:
	.zero 256
	.globl g_activeControllerInput_MAYBE
g_activeControllerInput_MAYBE:
	.zero 64
	.text
)");

// <process.h> for the systems that are not Windows: the C runtime's way of starting a thread, which the host's
// units use for their own threads.
#pragma once
#include <windows.h>

static inline uintptr_t _beginthreadex(void * security, unsigned stack, unsigned (* routine)(void *), void * parameter, unsigned flags, unsigned * id) {
	return (uintptr_t)KernelCreateThread((SECURITY_ATTRIBUTES *)security, stack, (LPTHREAD_START_ROUTINE)routine, parameter, flags, (DWORD *)id);
}

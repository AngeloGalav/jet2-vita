// Threads the game creates suspended. Windows starts a thread by running the DLLs' thread attach code under the
// loader lock; CRI's ADX suspends and resumes its threads from outside at any time, which the Xbox allows, and a
// thread suspended there holds the loader lock for good. Such a thread here runs its start first and stops itself
// after it, so a suspension always finds it in the game's code.
#include <windows.h>

extern "C" void HostLowThread(LPTHREAD_START_ROUTINE * routine, void ** parameter);   // host/lowmem.cpp

namespace {

struct Start {
	LPTHREAD_START_ROUTINE routine;
	void * parameter;
	HANDLE started;
};

DWORD WINAPI Trampoline(void * data) {
	Start start = *(Start *)data;
	SetEvent(start.started);
	SuspendThread(GetCurrentThread());
	return start.routine(start.parameter);
}

}  // namespace

extern "C" HANDLE __stdcall HostCreateThread(SECURITY_ATTRIBUTES * security, SIZE_T stack, LPTHREAD_START_ROUTINE routine,
                                            void * parameter, DWORD flags, DWORD * id) {
	HostLowThread(&routine, &parameter);
	if (!(flags & CREATE_SUSPENDED)) return CreateThread(security, stack, routine, parameter, flags, id);
	Start start = { routine, parameter, CreateEventA(nullptr, TRUE, FALSE, nullptr) };
	HANDLE thread = CreateThread(security, stack, Trampoline, &start, flags & ~CREATE_SUSPENDED, id);
	if (!thread) {
		CloseHandle(start.started);
		return nullptr;
	}
	WaitForSingleObject(start.started, INFINITE);
	CloseHandle(start.started);
	// past SetEvent it holds no lock; wait until it has stopped itself, so the caller's ResumeThread starts it
	for (;;) {
		DWORD count = SuspendThread(thread);
		ResumeThread(thread);
		if (count >= 1) break;
		Sleep(0);
	}
	return thread;
}

namespace {

// A thread of CAlertableThread parks itself, at the APC of its alertable wait: it holds no lock there.
void CALLBACK Park(ULONG_PTR parked) {
	SetEvent((HANDLE)parked);
	SuspendThread(GetCurrentThread());
}

}  // namespace

// CAlertableThread::Suspend (MUSASHI/CAlertableThread.hpp, x64/edits.py HOOKS). The Xbox suspends the thread wherever
// it is; here it can be inside the heap (its wait makes a vector each time round), and with it suspended there every
// allocation of the other threads waits for it, for good when the game does not resume it (CFileStream with the flag
// 0x80). The thread suspends itself instead, at its next alertable wait, and this returns when it has: once the
// step of its callback it is in has ended, at once while it waits. Suspended already, it is counted again, as
// SuspendThread does.
extern "C" void __stdcall HostSuspendThread(HANDLE thread) {
	DWORD count = SuspendThread(thread);
	if (count == (DWORD)-1) return;
	if (count > 0) return;   // parked by an earlier call: one more to resume, as on the Xbox
	ResumeThread(thread);
	if (GetThreadId(thread) == GetCurrentThreadId()) {
		SuspendThread(thread);
		return;
	}
	HANDLE parked = CreateEventA(nullptr, TRUE, FALSE, nullptr);
	if (!parked || !QueueUserAPC(Park, thread, (ULONG_PTR)parked)) {
		if (parked) CloseHandle(parked);
		SuspendThread(thread);
		return;
	}
	HANDLE handles[2] = { parked, thread };   // the thread ending ends the wait too
	if (WaitForMultipleObjects(2, handles, FALSE, INFINITE) == WAIT_OBJECT_0) {
		// past SetEvent it holds no lock: wait until it has stopped itself
		for (;;) {
			DWORD c = SuspendThread(thread);
			if (c == (DWORD)-1) break;
			ResumeThread(thread);
			if (c >= 1) break;
			Sleep(0);
		}
	}
	CloseHandle(parked);
}

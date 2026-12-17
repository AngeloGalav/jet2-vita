#pragma once
#include <windows.h>
#include <stdio.h>
// Input logging and replay (host/inputlog.cpp)
#pragma pack(push, 1)
struct LogPad {   // the Xbox pad's state, as host/input.cpp's XPad
	WORD buttons;
	BYTE analog[8];
	SHORT lx, ly, rx, ry;
};
#pragma pack(pop)
void InputLogPad(int port, LogPad & pad);   // records the pad's state, or replaces it with the recorded one
DWORD InputLogMask(DWORD mask);             // the pads plugged in: recorded, or the recorded ones
void InputLogFrame();                       // once a frame
LogPad InputLogShown(int port);             // the pad's state as the game was last given it (the flight recorder, host/log.cpp)
// Appends a run's recording to a log, between a "RECORDING <name> <bytes>" line and "RECORDING END": this run's so far
// (session null) or logs\<session>; past most bytes its header and its newest part. False when there is none.
bool InputLogCopy(const char * session, FILE * out, size_t most);
bool InputReplaying();

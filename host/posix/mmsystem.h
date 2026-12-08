// <mmsystem.h> for the systems that are not Windows: the format of a sound, which the game hands DirectSound as
// Windows lays it out, eighteen bytes.
#pragma once
#include <windows.h>

#pragma pack(push, 1)
typedef struct tWAVEFORMATEX {
	WORD wFormatTag, nChannels;
	DWORD nSamplesPerSec, nAvgBytesPerSec;
	WORD nBlockAlign, wBitsPerSample, cbSize;
} WAVEFORMATEX;
#pragma pack(pop)
#define WAVE_FORMAT_PCM 1

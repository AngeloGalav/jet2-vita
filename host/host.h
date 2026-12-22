#pragma once
#include <stdio.h>
void HostDumpThread(void * thread);
void HostDumpOtherThreads();
void HostLog(const char * format, ...);
extern char g_card[128];
void HostMachine(char * text, size_t size);
void HostLogEnded(const char * why);   // the log's last line when the game closes as it should (host/log.cpp)
void HostKeepCrashFilter();           // the crash report's filter set again, in case another took its place
void HostEvent(const char * format, ...);   // a line of the flight recorder, written to the log at a crash (host/log.cpp)
void HostRecentLog(FILE * out);   // the last lines logged, oldest first
[[noreturn]] void HostFatal(const char * format, ...);

// Where the time of a frame goes, for the hitch log: seconds and counts since the last frame.
enum { SPENT_COMPILE, SPENT_HASH, SPENT_CREATE, SPENT_KINDS };
extern double g_spent[SPENT_KINDS];
extern unsigned g_spentCount[SPENT_KINDS];
double HostSeconds();
#include <string>
void HostShaderFailed(const std::string & source, const char * errors);   // logs it and saves the source (device.cpp)

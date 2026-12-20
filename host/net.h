#pragma once
// Multiplayer over the network (host/net.cpp): the versus mode played by people on different machines.
#include "inputlog.h"   // LogPad: the Xbox pad's state

namespace net {

// A session: this process was started to play one (JSRF_NET), every machine of it runs the same game from its first
// tick and only the pads cross the network.
bool Session();
int Players();
int Slot();                              // the port of this machine's player
void Boot();                             // reads JSRF_NET, before the options are read (host/window.cpp)
void Options();                          // the session's settings over the player's own (host/window.cpp ReadOptions)
void Tick(const LogPad & local);         // before a tick's pads are read: this machine's pad as it is now; returns
                                         // when every player's pad of the tick is here
void Pad(int port, LogPad & pad);        // a player's pad this tick
void Checkpoint(unsigned long tick, unsigned hash);   // the game's state after a tick, compared between the machines
double Pace();                           // the factor of a tick's time that keeps the machines together
void End(const char * why);              // leaves the session: the game starts again without it
bool MainThread();                       // the caller is the game's thread (its file reads are waited for)
// A session that rewinds (JSRF_NET_ROLLBACK, in the build that can save the game: build.py --state). The tick about
// to be run is one played again after a rewind, which the game draws and the host does not; and whether every pad
// of the ticks before it was a player's own, not a guess: only then is its state one to compare between machines.
bool Replayed();
unsigned Serving();                      // the session's tick whose pads the game has now
bool Settled();

}

#ifndef _WIN32
#include <string>
// One HTTP request where there is no WinHTTP (host/net.cpp): of an http or https address, with its method, any more
// header lines (each ended "\r\n") and a body if there is one, no wait longer than the milliseconds. False if no
// answer came; else the answer's status, and its body up to about `most` bytes.
bool HostHttp(const std::string & url, const char * method, const std::string & headers, const std::string & body, int milliseconds,
              size_t most, int & status, std::string & answer);
#endif

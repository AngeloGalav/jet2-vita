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
// A session that rewinds (JSRF_NET_ROLLBACK). The tick about
// to be run is one played again after a rewind, which the game draws and the host does not; and whether every pad
// of the ticks before it was a player's own, not a guess: only then is its state one to compare between machines.
bool Replayed();
unsigned Serving();                      // the session's tick whose pads the game has now
bool Settled();
// In a session that rewinds (this one's, or a race session of the online world: host/online.cpp), the tick being run
// and whether it is one played again; false in none
bool Ticking(unsigned & serving, bool & replaying);

}

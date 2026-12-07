#pragma once
// The host's port, opened in its router (host/portmap.cpp) so that a player with the code gets in with nothing more.
#include <stdint.h>

// Asks the router, on a thread of its own, to send what comes to it from the internet at this UDP port on to this
// machine (lan: its address on its network, in the network's byte order)
void PortMapOpen(uint32_t lan, int port);
// 0 still asking, 1 open (the port the internet sends to, and the router's internet address if it said: else 0),
// -1 the router has no way to be asked, or would not
int PortMapState(int * externalPort, uint32_t * externalIp);
// Each tick while the game is hosted: a router that opens a port only for a time is asked again
void PortMapKeep();
// The port is closed again (a thread's work; wait: until it is done, as the game ends)
void PortMapClose(bool wait);

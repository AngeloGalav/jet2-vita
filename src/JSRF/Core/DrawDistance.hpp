/* JSRF PC port: JSRF/Core/DrawDistance.hpp
The launcher's distances (host/window.cpp):
- the draw distance (jsrf.ini "farplane"): the far plane, past which nothing is drawn, 5000 as on the Xbox, up to 22000
  (DrawFarScale, MUSASHI/DeviceLights.cpp's SetProjection through x64/edits.py);
- the object draw distance ("objectdistance"): the distances past which the game leaves things out or fades them (the
  stage objects' 400 and 500, the walkers' and enemies' fades, the pickups', the effects', the particles', the tag
  marks'), multiplied by DrawScale(), the units over the original's 500, up to 44;
- the visibility list ("visibilitylist"): the stage's lists of what can be seen from each region decide which regions are
  drawn, as the original; off, every region that some list shows is (DrawAll: a region in no list is never seen in the
  original, and the Garage keeps a blank white wall in one). The lists were made for the original's reach and are wrong in
  places even at it (in the skyscraper district a tower and the lights beyond Gum). The game's logic keeps to them either
  way (JSRF/Files/StageBin.cpp's g_regionsInSight).
The fog is the original's whatever they are; the launcher's No fog (host/device.cpp) takes it away.

Hooked into Jet2's culling by x64/edits.py, for the x64 build alone: the Authentic mode (tools/build_x86.py) is the
original's.
*/
#pragma once

extern "C" float HostDrawDistance(void);

// the factor, 1 to 44 (read each time: the pause screen's settings change it in play)
inline float DrawSetting() {
	return HostDrawDistance();
}

inline float DrawScale() {
	float f = DrawSetting();
	return f < 1.0f ? 1.0f : f;
}

// every region of the stage that some list shows drawn: the launcher's visibility list off
extern "C" int HostVisibilityList(void);
inline bool DrawAll() {
	return !HostVisibilityList();
}

// the far plane's: the launcher's draw distance over the original's 5000 (host/window.cpp HostFarScale)
float HostFarScale();
inline float DrawFarScale() { return HostFarScale(); }

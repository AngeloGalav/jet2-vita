/* JSRF PC port: JSRF/Core/DrawDistance.hpp
The launcher's distances (host/window.cpp):
- the draw distance (jsrf.ini "farplane"): the far plane, past which nothing is drawn, 5000 as on the Xbox, up to 10000
  (DrawFarScale, MUSASHI/DeviceLights.cpp's SetProjection through x64/edits.py);
- the object draw distance ("objectdistance"): the distances past which the game leaves things out or fades them (the
  stage objects' 400 and 500, the walkers' and enemies' fades, the pickups', the effects', the particles', the tag
  marks'), multiplied by DrawScale(), the units over the original's 500, up to 20.
Which regions of a stage are drawn is the stage's own lists of what can be seen from each, with what tools/seen.cpp
found in sight and not in them (JSRF/Files/StageBin.cpp, x64/edits.py).
The fog is the original's whatever they are; the launcher's No fog (host/device.cpp) takes it away.

Hooked into Jet2's culling by x64/edits.py.
*/
#pragma once

extern "C" float HostDrawDistance(void);

// the factor, 1 to 20, and down to a half on the Vita (read each time: the pause screen's settings change it in play)
inline float DrawSetting() {
	return HostDrawDistance();
}

inline float DrawScale() {
	float f = DrawSetting();
	return f < 0.5f ? 0.5f : f;
}

// the far plane's: the launcher's draw distance over the original's 5000 (host/window.cpp HostFarScale)
float HostFarScale();
inline float DrawFarScale() { return HostFarScale(); }

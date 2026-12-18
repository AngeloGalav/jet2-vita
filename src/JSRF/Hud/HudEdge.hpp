/* JSRF PC port: where the HUD of play is on a window wider than the disc's 4:3 picture.

The game draws its 2D on a picture of 640x480, which the host shows in the middle of the window; what is drawn past
that picture's sides, x under 0 or over 640, shows beside it. Each part of the HUD of play is drawn from the window's
edge on its side: its own draw adds HudDx of that side to the x it has on the disc, where it is measured from the
picture's edge. The score, the tricks and their counters are the left side's; the health, the cans, the counts under
them, the lap and the place the right's.

The disc keeps its HUD well in from the edge of a television's picture, which a monitor shows whole: the health gauge
ends 53 from it, the score begins 45 in. HudDx brings a part HUD_NEARER closer to the window's edge than the disc has it
to the picture's (no more than the window is wider on that side, so a window barely wider than 4:3 has what 4:3 has).

Nothing moves in a menu, whose pictures stay 4:3 in the middle, nor with a second player's camera: each player's HUD
is in their own part of the screen. */
#ifndef HUDEDGE_HPP
#define HUDEDGE_HPP

#include "../Menu/CharacterGridMenu.hpp"   // MenuVertex, CQuadBatch
#include "../../MUSASHI/MMatrix.hpp"
#include "../../MUSASHI/MGameGL.hpp"

static const float HUD_NEARER = 24.0f;

// How far a part of that side (-1 left, 1 right) is from where the disc draws it, on the 640x480 picture
float HudDx(int side);   // Event/HostGlue.cpp
// What the port itself draws at a side of the window, in play or in an event scene (the chat, the race's clock, the
// gangs' shares, the prompt to skip a scene): as far from the window's edge as it is put from the picture's
float HudWindowDx(int side);   // Event/HostGlue.cpp
// Of a part that is on either side (the counter that the windows of both sides use): by where it is
inline float HudDxAt(float x) { return HudDx(x < 320.0f ? -1 : 1); }

// A quad of a part, written dx aside (mode: CQuadBatch::WriteQuad's, 0 four corners, 1 two, 2 three)
inline HRESULT HudWriteQuad(CQuadBatch * quad, const MenuVertex * source, UINT mode, float dx) {
	MenuVertex moved[4];
	int count = mode == 0 ? 4 : mode == 1 ? 2 : 3;
	for (int i = 0; i < count; i++) {
		moved[i] = source[i];
		moved[i].x += dx;
	}
	return quad->WriteQuad(moved, mode);
}

// A model of a part (the can, the pictures beside it), which is drawn in the scene's projection at the depth z: the
// matrix moved by what dx of the picture is there
inline void HudTranslate(float dx, float z) {
	if (dx != 0.0f) TranslateX(dx * z * g_projectionBuffer.m[2][3] / 320.0f);
}

#endif

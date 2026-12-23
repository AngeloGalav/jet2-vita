/* JSRF PC port: the port's own card among the logos at boot, on the systems that show one (HostPortCredits: the
Vita). Opening (Menu/Opening.cpp, by x64/edits.py) shows it after the last logo and before the screen about graffiti,
for five seconds or until a button is pressed. */

#include "../Event/Action.hpp"

void drawText(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str);
float TextStringWidth(float scaleFactor, char * text);
extern "C" unsigned long HostFrameNumber(void);   // host/device.cpp

void PortCreditsDraw() {
	static unsigned long drawn = (unsigned long)-1;
	unsigned long frame = HostFrameNumber();
	if (frame == drawn) return;
	drawn = frame;
	static const struct { float y, scale; D3DCOLOR colour; const char * text; } lines[] = {
		{ 120.0f, 0.95f, 0xFFFFFFFF, "AI-assisted port by AngeloGalav" },
		{ 152.0f, 0.6f, 0xFFFFA000, "github.com/AngeloGalav" },
		{ 220.0f, 0.75f, 0xFFFFFFFF, "Based on the work of:" },
		{ 262.0f, 0.75f, 0xFFFFFFFF, "2Jet2Set's Jet2 and Jet2Decomp" },
		{ 288.0f, 0.6f, 0xFFFFA000, "github.com/2Jet2Set/Jet2" },
		{ 330.0f, 0.75f, 0xFFFFFFFF, "Rinnegatamante's vitaGL" },
		{ 356.0f, 0.6f, 0xFFFFA000, "github.com/Rinnegatamante/vitaGL" },
	};
	for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++)
		drawText(320.0f - TextStringWidth(lines[i].scale, (char *)lines[i].text) * 0.5f, lines[i].y, 1.1f, lines[i].colour,
		         lines[i].scale, lines[i].scale, (char *)lines[i].text);
}

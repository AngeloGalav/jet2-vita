/* JSRF Decompilation: JSRF/Hud/CTextRenderer.hpp
Declarations for the object at 0x0003C150 (see CTextRenderer.cpp): the action
CTextRenderer (id 0x1166, vtable 0x001CA440, 20 slots) that draws the game text
with two glyph sheets (the Japanese one and the Latin one), the global functions
that talk to it, and the character code helpers.
*/

#ifndef CTEXTRENDERER_HPP
#define CTEXTRENDERER_HPP

#include "../Event/Action.hpp"
#include <xtl.h>

// The font sheets, two of 0x28 bytes at 0x001F8B20. Glyph n of the sheet is
// split into the page n / perPage, the row (n % perPage) / cols and the column
// (n % perPage) % cols.
struct FontSheet {
	int   pages;        // 0x00, files that FileGet(eFILETYPE_MARKFONTORDEFAULT) reads, one per page
	int   firstFile;    // 0x04
	float textureWidth; // 0x08, width of the sheet's texture in pixels
	int   perPage;      // 0x0C, glyphs on a page
	float cellWidth;    // 0x10
	float cellHeight;   // 0x14
	int   cols;         // 0x18
	int   rows;         // 0x1C
	float du;           // 0x20, width of a cell in the texture
	float dv;           // 0x24
};
extern FontSheet g_fontSheets[2];

// Ranges of the Shift-JIS codes (five lower bounds, then the offsets of the
// ASCII and half-width ranges at [5] and [6]), and the first glyph of each
// range and the glyph counts, at 0x001F8B70 and 0x001F8B80.
extern WORD g_codeRangeBounds[8];
extern int  g_glyphRangeStart[7];

// Table of Shift-JIS codes by glyph (0x001F7088) and the Latin glyph widths
// (0x001F8640, 0x9C entries of 8 bytes)
struct FontCode {
	WORD code;
	WORD glyph;
};
extern FontCode g_fontCodes[];
struct FontWidth {
	WORD  code;
	WORD  glyph;     // 1-based cell in the sheet
	short offset;    // -1 when the glyph has the whole cell
	short width;
};
extern FontWidth g_latinWidths[0xA0];   // port: the four behind the font's own are the pad's symbols (x64/edits.py)

// A glyph waiting to be drawn (0x30 bytes)
struct TextGlyph {
	int      sheet;        // 0 Japanese, 1 Latin
	int      page;
	float    x;
	float    y;
	float    width;
	float    height;
	float    u0;
	float    v0;
	float    u1;
	float    v1;
	float    z;
	D3DCOLOR colour;
};

// The glyphs of one string index and sheet: 320 a page, up to five pages
// Port: 1024 a page. The pause screen's settings (Menu/PauseSettings.cpp) are more than 320 letters, and the rows past
// them were not drawn.
enum { TEXT_PAGE_GLYPHS = 1024 };
struct TextBuffer {
	int           count[5];
	int           texture[5];     // g_textureSlots texture index of each page
	TextGlyph glyphs[5][TEXT_PAGE_GLYPHS];
};

// Vertex of the quads (the same layout as MenuVertex of CharacterGridMenu.hpp)
struct TextVertex {
	float    x;
	float    y;
	D3DCOLOR colour;
	DWORD    specular;
	float    u;
	float    v;
};

// COM-style quad batch object that g_drawFactory's slot 9 makes (0x140
// vertices); called with itself as the first stack argument
#include "../../MUSASHI/CQuadBatch.hpp"

struct CTextRenderer : CActBase {
	CQuadBatch *  quad;           // 0x44
	TextBuffer  buffers[2][2];  // 0x48, [string index][sheet]
	int             queuedCount_MAYBE[2];
	float           z[2];           // 0x4B0F0
	D3DCOLOR        colours[2];     // 0x4B0F8
	float           scales[2][2];   // 0x4B100
	float           positions[2][2];// 0x4B110
	float           xStart[2];      // 0x4B120, where '$n' goes back to
	int             alphas[2];      // 0x4B128
	int             strIndex;       // 0x4B130, 0 for the text, 1 for the Ex text

	CTextRenderer(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag);   // 0x0003C150
	virtual ~CTextRenderer();                                      // 0x0003C2B0, scalar deleting destructor 0x0003CA00
	virtual void DrawListDefault(unsigned drawPass);                // 0x0003C310

	// Exec0 and draw passes of the other states
	void Exec0Event()          { Exec0Default(); }
	void Exec0CoveredPause()   { Exec0Default(); }
	void Exec0FreezeCam()      { Exec0Default(); }
	void Exec0UncoveredPause() { Exec0Default(); }
	void DrawListEvent          (unsigned drawPass) { DrawListDefault(drawPass); }
	void DrawListCoveredPause   (unsigned drawPass) { DrawListDefault(drawPass); }
	void DrawListFreezeCam      (unsigned drawPass) { DrawListDefault(drawPass); }
	void DrawListUncoveredPause (unsigned drawPass) { DrawListDefault(drawPass); }

	int   CodeRange(WORD code);
	int   FindGlyphInRange(int kind, WORD code);
	int   FindGlyphAbove(WORD code);
	int   FindLatinGlyph(int hint, WORD code);
	void  SetTextColour(int colour);
	void  AddJapaneseGlyph(WORD code);
	float AddLatinGlyph(WORD c);
	int   DrawMissingSouls(char * str);
	void  LayOut(char * str);
	void  DrawText(float x, float y, float depth, D3DCOLOR colour, float scaleX, float scaleY, char * str);
	void  DrawTextEx(float x, float y, float depth, D3DCOLOR colour, float scaleX, float scaleY, char * str);
	float LatinWidth(WORD c);
	void  FillGlyph(char * str, TextGlyph * out);
	float StringWidth(float scaleFactor, char * text);
};

// Draw a string; cdecl, positions in 640x480 pixels
void drawText(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str);
void drawTextEx(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str);
void FillTextGlyph(char * str, struct TextGlyph * out);
float TextStringWidth(float scaleFactor, char * text);

#endif

/* JSRF Decompilation: JSRF/Hud/CTextRenderer.cpp
Object 0x0003C150-0x0003D36F: the action CTextRenderer (id 0x1166, vtable 0x001CA440; the
exception handler 0x00187168 serves its constructor and destructor), the character
code helpers it uses and the global functions that find it and hand it a string.

The text. Two sheets of glyphs: the Japanese one (Shift-JIS, 19 x 19 cells a page, four
pages) and the Latin one (variable width, two pages). The draw functions put a glyph
record for each character into a buffer (string index x sheet x page, 320 a page) and
the draw pass sends them to the quad batch object (this->quad) page by page.
String codes after '$': 'c' colour (digit), 'g' a number of souls left, 'n' a new line,
'x' a column (three digits), '$' a dollar sign.

Port: the draw pass sends each string as a draw of its own, where the original sends every string of a page in one, so
that widescreen places each by where it is (see PlaceOf in host/device.cpp): the name and words of a message box no
longer go with a trick name to the edge of the screen.
*/

#include <stdlib.h>
#include "CTextRenderer.hpp"
#include "../Files/SaveData.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"
#include "../Files/Language.hpp"
#include "../../MUSASHI/CDrawFactory.hpp"
#include "../../MUSASHI/CMGameGL.hpp"

extern int g_texIndexPerStage[4];
extern BOOL g_alphaBlendEnabled;
void WriteDigits(UINT value, UINT digits, int * out, int fill);

// The glyphs that begin a string, by string index, sheet, page and glyph: the draw pass ends a draw before each.
static bool s_stringStart[2][2][5][TEXT_PAGE_GLYPHS];

// Marks the first glyph each page received from the string just laid out; counts: the pages' glyphs before it.
static void MarkStringStart(CTextRenderer * renderer, int counts[2][5]) {
	for (int sheet = 0; sheet < 2; sheet++)
		for (int page = 0; page < 5; page++) {
			int before = counts[sheet][page];
			if (renderer->buffers[renderer->strIndex][sheet].count[page] > before && before < TEXT_PAGE_GLYPHS)
				s_stringStart[renderer->strIndex][sheet][page][before] = true;
		}
}

static void CountGlyphs(CTextRenderer * renderer, int counts[2][5]) {
	for (int sheet = 0; sheet < 2; sheet++)
		for (int page = 0; page < 5; page++)
			counts[sheet][page] = renderer->buffers[renderer->strIndex][sheet].count[page];
}

#ifdef PORT_DEV
// port: the test builds' menu (Menu/DevMenu.cpp)
BOOL DevMenuHidesText();
void DevMenuBackdrop();
#endif

// Address: 0x0003C150
// Status: matching
CTextRenderer::CTextRenderer(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	for (int i = 0; i < 2; i++) {
		this->z[i] = 1.5f;
		this->colours[i] = 0xFFFFFFFF;
		this->scales[i][0] = 1.0f;
		this->scales[i][1] = 1.0f;
		this->positions[i][0] = 0.0f;
		this->xStart[i] = 0.0f;
		this->positions[i][1] = 0.0f;
		this->alphas[i] = 0xFF;
	}
	this->strIndex = 0;
	if (g_drawFactory->createChild(0x140, 0, &this->quad) < 0) {
		this->quad = NULL;
	}
	for (int sheet = 0; sheet < 2; sheet++) {
		const FontSheet * font = &g_fontSheets[sheet];
		for (int page = 0; page < font->pages; page++) {
			this->buffers[0][sheet].count[page] = 0;
			this->buffers[0][sheet].texture[page] = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_MARKFONTORDEFAULT, font->firstFile + page, 0, 0));
			this->buffers[1][sheet].count[page] = 0;
			this->buffers[1][sheet].texture[page] = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_MARKFONTORDEFAULT, font->firstFile + page, 0, 0));
		}
	}
	this->queuedCount_MAYBE[0] = 0;
	this->queuedCount_MAYBE[1] = 0;
}

// Address: 0x0003CA00
// Status: matching
// Scalar deleting destructor (compiler generated)

// Address: 0x0003CA20
// Status: matching
// Adds the glyph of a Shift-JIS code from the Japanese sheet to the buffer of the string
// index (320 at most a page).
void CTextRenderer::AddJapaneseGlyph(WORD code) {
	int glyph;
	int range = CodeRange(code);
	if (range == 4) {
		glyph = FindGlyphAbove(code);
	} else if (range == -1) {
		glyph = -1;
	} else {
		glyph = this->FindGlyphInRange(range, code);
	}
	int page = 0;
	int row;
	int col;
	if (glyph != -1) {
		page = glyph / g_fontSheets[0].perPage;
		glyph = glyph % g_fontSheets[0].perPage;
		row = glyph / g_fontSheets[0].cols;
		col = glyph % g_fontSheets[0].cols;
	}
	if (page >= g_fontSheets[0].pages) {
		glyph = -1;
		page = 0;
	}
	int count = this->buffers[this->strIndex][0].count[page];
	if (count < TEXT_PAGE_GLYPHS - 1) {   // port: 0x13F of the original's 320
		TextGlyph * entry = &this->buffers[this->strIndex][0].glyphs[page][count];
		entry->colour = this->colours[this->strIndex];
		entry->x = this->positions[this->strIndex][0];
		entry->y = this->positions[this->strIndex][1];
		entry->z = this->z[this->strIndex];
		entry->width = g_fontSheets[0].cellWidth * this->scales[this->strIndex][0];
		entry->height = g_fontSheets[0].cellHeight * this->scales[this->strIndex][1];
		entry->page = page;
		entry->sheet = 0;
		if (glyph != -1) {
			entry->u0 = col * g_fontSheets[0].du;
			entry->v0 = row * g_fontSheets[0].dv;
			entry->u1 = g_fontSheets[0].du + entry->u0;
			entry->v1 = g_fontSheets[0].dv + entry->v0;
		} else {
			entry->u0 = 0;
			entry->v0 = 0;
			entry->u1 = 1.0f;
			entry->v1 = 1.0f;
		}
		this->buffers[this->strIndex][0].count[page]++;
	}
}

// Address: 0x0003CBC0
// Status: matching
// Adds the glyph of a Latin character from the second sheet to the buffer of the string
// index and returns its width. A character that the width table does not have keeps the
// row and column of an uninitialized local (the original does the same).
// The proportional width is read from the table twice (a short local splits its movsx).
float CTextRenderer::AddLatinGlyph(WORD c) {
	float result = 0.0f;
	int cell;
	if (c < 0x80) {
		cell = (WORD)c - g_codeRangeBounds[5];
	} else {
		cell = ((WORD)c - g_codeRangeBounds[6]) + g_glyphRangeStart[6];
	}
	int entry = this->FindLatinGlyph(cell, (WORD)c);
	int page = 0;
	int row;
	int col;
	if (entry != -1) {
		int glyph = g_latinWidths[entry].glyph - 1;
		page = glyph / g_fontSheets[1].perPage;
		cell = glyph % g_fontSheets[1].perPage;
		row = cell / g_fontSheets[1].cols;
		col = cell % g_fontSheets[1].cols;
	}
	// port: a character the font has no glyph of (a backslash, in a line of the chat) is a blank of a cell's width. The
	// original went on with the entry before the table's first, whose numbers drew the sheet itself across the screen
	if (page >= g_fontSheets[1].pages || entry == -1) {
		cell = -1;
		page = 0;
	}
	int count = this->buffers[this->strIndex][1].count[page];
	if (count < TEXT_PAGE_GLYPHS - 1) {   // port: 0x13F of the original's 320
		TextGlyph * glyph = &this->buffers[this->strIndex][1].glyphs[page][count];
		glyph->colour = this->colours[this->strIndex];
		// port: the pad's symbols in their own colours, but where the text is black (a shadow)
		if (c >= 1 && c <= 4 && (glyph->colour & 0xFFFFFF) != 0) {
			static const D3DCOLOR symbols[4] = { 0x7CB2E8, 0xFF6666, 0xF090D0, 0x40E2A0 };
			glyph->colour = (glyph->colour & 0xFF000000) | symbols[c - 1];
		}
		glyph->x = this->positions[this->strIndex][0];
		glyph->y = this->positions[this->strIndex][1];
		glyph->z = this->z[this->strIndex];
		glyph->page = page;
		glyph->sheet = 1;
		if (cell != -1) {
			short offset = g_latinWidths[entry].offset;
			if (offset == -1) {
				glyph->width = g_fontSheets[1].cellWidth * this->scales[this->strIndex][0] * 0.76f;
				glyph->u0 = col * g_fontSheets[1].du;
				glyph->u1 = glyph->u0 + g_fontSheets[1].du;
			} else {
				float scale = 1.0f / g_fontSheets[1].textureWidth;
				float u0 = offset * scale;
				float u1 = g_latinWidths[entry].width * scale;
				glyph->width = g_latinWidths[entry].width * this->scales[this->strIndex][0] * 0.76f;
				glyph->u0 = u0;
				glyph->u1 = u1 + u0;
			}
			glyph->height = g_fontSheets[1].cellHeight * this->scales[this->strIndex][1] * 0.76f;
			// Port: the rows half a texel inside the cell (x64/edits.py HOOKS). The cells touch, and text is
			// filtered, so the top row of pixels read half of the cell above's last row: a line over the s of "Immortals",
			// the bottom of the g above it on the page
			glyph->v0 = row * g_fontSheets[1].dv + 0.5f / g_fontSheets[1].textureWidth;
			glyph->v1 = row * g_fontSheets[1].dv + g_fontSheets[1].dv - 0.5f / g_fontSheets[1].textureWidth;
		} else {
			glyph->width = g_fontSheets[1].cellWidth * this->scales[this->strIndex][0] * 0.76f;
			glyph->height = g_fontSheets[1].cellHeight * this->scales[this->strIndex][1] * 0.76f;
			glyph->u0 = 0;
			glyph->u1 = 0;
			glyph->v0 = 1.0f;
			glyph->v1 = 1.0f;
		}
		this->buffers[this->strIndex][1].count[page]++;
		result = glyph->width;
	}
	return result;
}

// Address: 0x0003CE10
// Status: matching
// '$g': two digits of the number of souls still missing for the number in the string,
// drawn as glyphs; moves the position back by the width of the glyphs.
// The Latin digit is a char local: passed inline, the movsx lands in ecx and VC7 cannot
// set ecx to this before the language branch as the original does.
int CTextRenderer::DrawMissingSouls(char * str) {
	char digits[3];
	digits[0] = str[0];
	digits[1] = str[1];
	digits[2] = 0;
	int missing = atol(digits);
	missing -= g_SaveData.GetSoulCount();
	if (missing < 0) {
		missing = 0;
	}
	int glyphs[2];
	WriteDigits(missing, 2, glyphs, -1);
	for (int i = 0; i < 2; i++) {
		if (glyphs[i] >= 0) {
			if (g_Language.Get() == eLANGUAGE_JA) {
				this->AddJapaneseGlyph(glyphs[i] + 0x824F);
				this->positions[this->strIndex][0] = g_fontSheets[0].cellWidth * this->scales[this->strIndex][0] + this->positions[this->strIndex][0];
				this->positions[this->strIndex][0] = this->positions[this->strIndex][0] - (this->scales[this->strIndex][0] + this->scales[this->strIndex][0]);
			} else {
				char digit = glyphs[i] + '0';
				float width = this->AddLatinGlyph(digit);
				this->positions[this->strIndex][0] = width + this->positions[this->strIndex][0];
				this->positions[this->strIndex][0] = this->positions[this->strIndex][0] - this->scales[this->strIndex][0] * 4.0f;
			}
		}
	}
	return missing;
}

// Address: 0x0003CF20
// Status: matching
// Lays out a string: Latin characters from the second sheet, Shift-JIS pairs from the
// first, and the '$' codes (see the head of the file). Each character moves the
// position by its width less a small overlap. '$x' fills three digits and puts the
// terminator in digits[4], so digits[3] is uninitialized (the original's defect; the
// 8-byte frame and the store at +4 show it).
// The original pushes the 16-bit Shift-JIS code without a movzx, so AddJapaneseGlyph (and
// FindGlyphInRange, which it passes the code to) take a WORD; '$x' calls 0x0017C743, the
// CRT atoi (a jmp to atol).
// Spelling: `c &= 0xFF` and `second & 0xFF` give the movsx/and and movzx cx, cl pairs;
// the width is a local so the call comes before the position address; `code & 0xFF`
// for '$$' gives the original's `and eax, 0xff`; case order is the block order.
void CTextRenderer::LayOut(char * str) {
	while (*str != 0) {
		WORD c = *str++;
		c &= 0xFF;
		if (c >= 0x80 && c < 0xA0) {
			WORD second = *str++;
			WORD code = c << 8 | (second & 0xFF);
			if (code != 0x8140) {
				this->AddJapaneseGlyph(code);
			}
			this->positions[this->strIndex][0] = g_fontSheets[0].cellWidth * this->scales[this->strIndex][0] + this->positions[this->strIndex][0];
			this->positions[this->strIndex][0] = this->positions[this->strIndex][0] - (this->scales[this->strIndex][0] + this->scales[this->strIndex][0]);
		} else if (c == '$') {
			char code = *str++;
			switch (code) {
			case 'c':
				this->SetTextColour(*str - '0');
				str++;
				break;
			case 'n':
				this->positions[this->strIndex][0] = this->xStart[this->strIndex];
				this->positions[this->strIndex][1] = g_fontSheets[0].cellHeight * this->scales[this->strIndex][1] + this->positions[this->strIndex][1];
				break;
			case 'x': {
				char digits[5];
				digits[0] = *str++;
				digits[1] = *str++;
				digits[2] = *str++;
				digits[4] = 0;
				this->positions[this->strIndex][0] = (float)atoi(digits);
				break;
			}
			case 'g':
				this->DrawMissingSouls(str);
				str += 2;
				break;
			case '$': {
				float width = this->AddLatinGlyph(code & 0xFF);
				this->positions[this->strIndex][0] += width;
				this->positions[this->strIndex][0] = this->positions[this->strIndex][0] - this->scales[this->strIndex][0] * 4.0f;
				break;
			}
			}
		} else if (c != ' ') {
			float width = this->AddLatinGlyph(c);
			this->positions[this->strIndex][0] += width;
			this->positions[this->strIndex][0] = this->positions[this->strIndex][0] - this->scales[this->strIndex][0] * 4.0f;
		} else {
			this->positions[this->strIndex][0] = g_fontSheets[1].cellWidth * this->scales[this->strIndex][0] * 0.532f + this->positions[this->strIndex][0];
		}
	}
}

// Address: 0x0003D170
// Status: matching
void CTextRenderer::DrawText(float x, float y, float depth, D3DCOLOR colour, float scaleX, float scaleY, char * str) {
#ifdef PORT_DEV
	if (DevMenuHidesText()) return;   // port: under the test builds' menu
#endif
	this->positions[this->strIndex][0] = x;
	this->xStart[this->strIndex] = x;
	this->positions[this->strIndex][1] = y;
	this->z[this->strIndex] = depth;
	this->colours[this->strIndex] = colour;
	this->alphas[this->strIndex] = colour >> 24;
	this->scales[this->strIndex][0] = scaleX;
	this->scales[this->strIndex][1] = scaleY;
	int counts[2][5];
	CountGlyphs(this, counts);
	this->LayOut(str);
	MarkStringStart(this, counts);
}

// Address: 0x0003D210
// Status: matching
// The same on string index 1, drawn at once (passes 7 and 8). The first x is a
// raw dword copy through the string index: VC7 then reloads the index for the
// xStart store and loads x on the FPU first, as the original does.
void CTextRenderer::DrawTextEx(float x, float y, float depth, D3DCOLOR colour, float scaleX, float scaleY, char * str) {
#ifdef PORT_DEV
	if (DevMenuHidesText()) return;   // port: under the test builds' menu
#endif
	this->strIndex = 1;
	this->positions[this->strIndex][0] = x;
	this->xStart[this->strIndex] = x;
	this->positions[this->strIndex][1] = y;
	this->z[this->strIndex] = depth;
	this->colours[this->strIndex] = colour;
	this->alphas[this->strIndex] = colour >> 24;
	this->scales[this->strIndex][0] = scaleX;
	this->scales[this->strIndex][1] = scaleY;
	int counts[2][5];
	CountGlyphs(this, counts);
	this->LayOut(str);
	MarkStringStart(this, counts);
	this->DrawListDefault(7);
	this->DrawListDefault(8);
	this->strIndex = 0;
}

// Address: 0x0003D2D0
// Status: matching
// Width of a Latin character at the scale of string index 0.
// The character is a WORD (StringWidth pushes it unextended). The empty-glyph test
// (offset -1) is a nested if returning the cell width before the proportional return;
// one && chain with the proportional return first puts the width in eax, not ecx.
// page is uninitialized when the glyph is not found (original defect).
float CTextRenderer::LatinWidth(WORD c) {
	int cell = (WORD)c - g_codeRangeBounds[5];
	int entry = this->FindLatinGlyph(cell, (WORD)c);
	int page = c;   // what the Xbox reads: past the sheets, so the width is a whole cell
	if (entry != -1) {
		page = (g_latinWidths[entry].glyph - 1) / g_fontSheets[1].perPage;
		cell = (g_latinWidths[entry].glyph - 1) % g_fontSheets[1].perPage;
	}
	if (entry != -1 && page < g_fontSheets[1].pages && cell != -1) {   // (port: none of it is a cell wide, as it is drawn)
		if (g_latinWidths[entry].offset == -1) {
			return g_fontSheets[1].cellWidth * this->scales[this->strIndex][0] * 0.76f;
		}
		return g_latinWidths[entry].width * this->scales[this->strIndex][0] * 0.76f;
	}
	return g_fontSheets[1].cellWidth * this->scales[this->strIndex][0] * 0.76f;
}

// Address: 0x0003C2B0
// Status: matching
CTextRenderer::~CTextRenderer() {
	if (this->quad != NULL) {
		this->quad->Release();
	}
}

// Address: 0x0003C310
// Status: matching
// Sends the glyphs of the string index to the quad batch, sheet by sheet and page by
// page (one texture a page). A change of z flushes the batch and sets the new z. Passes
// 0, 3 and 8 draw; passes 2 and 7 reset the draw order z of the action.
// Spelling: every buffer and glyph access is written out through this->strIndex (a
// buffer or glyph pointer local gives other registers and induction variables); the
// vertex positions copy from vertices[0] and [1] (y moves as a dword, x stays on the
// FPU); the queued count is a local before the flush call (the vtable is read after
// the inner call); `pending > 0` on the UINT gives the original's jbe.
void CTextRenderer::DrawListDefault(unsigned drawPass) {
	BOOL alphaBlend = g_alphaBlendEnabled;
	switch (drawPass) {
	case 0:
	case 3:
	case 8: {
		if (g_alphaBlendEnabled != 1) {
			g_alphaBlendEnabled = 1;
			g_pMGameGLInterface->setAlphaBlendEnabled(1);
		}
		g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
#ifdef PORT_DEV
		DevMenuBackdrop();
#endif
		for (int sheet = 0; sheet < 2; sheet++) {
			const FontSheet * font = &g_fontSheets[sheet];
			for (int page = 0; page < font->pages; page++) {
				if (this->buffers[this->strIndex][sheet].count[page] > 0) {
					if (g_texIndexPerStage[0] != this->buffers[this->strIndex][sheet].texture[page]) {
						g_texIndexPerStage[0] = this->buffers[this->strIndex][sheet].texture[page];
						g_pMGameGLInterface->setTextureByIndex(0, this->buffers[this->strIndex][sheet].texture[page]);
					}
					if (g_texIndexPerStage[1] != -1) {
						g_texIndexPerStage[1] = -1;
						g_pMGameGLInterface->setTextureByIndex(1, -1);
					}
					if (this->quad != NULL && this->quad->BeginBatch() >= 0) {
						float z = this->buffers[this->strIndex][sheet].glyphs[page][0].z;
						this->quad->SetScale(z, 0);
						for (int i = 0; i < this->buffers[this->strIndex][sheet].count[page]; i++) {
							bool start = s_stringStart[this->strIndex][sheet][page][i];
							s_stringStart[this->strIndex][sheet][page][i] = false;
							if (z != this->buffers[this->strIndex][sheet].glyphs[page][i].z || (start && i > 0)) {
								UINT queued = this->quad->EndBatch();
								this->quad->DrawQuads(queued);
								if (this->quad->BeginBatch() < 0) {
									break;
								}
								z = this->buffers[this->strIndex][sheet].glyphs[page][i].z;
								this->quad->SetScale(z, 0);
							}
							TextVertex vertices[4];
							vertices[0].x = this->buffers[this->strIndex][sheet].glyphs[page][i].x;
							vertices[0].y = this->buffers[this->strIndex][sheet].glyphs[page][i].y;
							vertices[0].colour = this->buffers[this->strIndex][sheet].glyphs[page][i].colour;
							vertices[0].specular = 0xFFFFFF;
							vertices[0].u = this->buffers[this->strIndex][sheet].glyphs[page][i].u0;
							vertices[0].v = this->buffers[this->strIndex][sheet].glyphs[page][i].v0;
							vertices[1].x = vertices[0].x + this->buffers[this->strIndex][sheet].glyphs[page][i].width;
							vertices[1].y = vertices[0].y;
							vertices[1].colour = this->buffers[this->strIndex][sheet].glyphs[page][i].colour;
							vertices[1].specular = 0xFFFFFF;
							vertices[1].u = this->buffers[this->strIndex][sheet].glyphs[page][i].u1;
							vertices[1].v = this->buffers[this->strIndex][sheet].glyphs[page][i].v0;
							vertices[2].x = vertices[0].x;
							vertices[2].y = vertices[0].y + this->buffers[this->strIndex][sheet].glyphs[page][i].height;
							vertices[2].colour = this->buffers[this->strIndex][sheet].glyphs[page][i].colour;
							vertices[2].specular = 0xFFFFFF;
							vertices[2].u = this->buffers[this->strIndex][sheet].glyphs[page][i].u0;
							vertices[2].v = this->buffers[this->strIndex][sheet].glyphs[page][i].v1;
							vertices[3].x = vertices[1].x;
							vertices[3].y = vertices[2].y;
							vertices[3].colour = this->buffers[this->strIndex][sheet].glyphs[page][i].colour;
							vertices[3].specular = 0xFFFFFF;
							vertices[3].u = this->buffers[this->strIndex][sheet].glyphs[page][i].u1;
							vertices[3].v = this->buffers[this->strIndex][sheet].glyphs[page][i].v1;
							this->quad->WriteQuad(vertices, 0);
						}
						UINT pending = this->quad->EndBatch();
						if (pending > 0) {
							this->quad->DrawQuads(pending);
						}
						this->buffers[this->strIndex][sheet].count[page] = 0;
					}
				}
			}
		}
		this->queuedCount_MAYBE[this->strIndex] = 0;
		if (g_alphaBlendEnabled != alphaBlend) {
			g_alphaBlendEnabled = alphaBlend;
			g_pMGameGLInterface->setAlphaBlendEnabled(alphaBlend);
		}
		break;
	}
	case 2:
	case 7:
		this->m_fZ = 0.0f;
	}
}

// Address: 0x0003C730
// Status: matching
// The range of the Shift-JIS code: -1 below the first, 0..3 below the next bounds, 3 or 4 above.
// A member although it ignores this: FillGlyph loads ecx with this before the call.
int CTextRenderer::CodeRange(WORD code) {
	if (code < g_codeRangeBounds[0]) {
		return -1;
	}
	if (code < g_codeRangeBounds[1]) {
		return 0;
	}
	if (code < g_codeRangeBounds[2]) {
		return 1;
	}
	if (code < g_codeRangeBounds[3]) {
		return 2;
	}
	return code < g_codeRangeBounds[4] ? 3 : 4;
}

// Address: 0x0003C790
// Status: matching
// The glyph of a code in range kind (0..3): searches the code table from the first glyph
// of the range. There is no default: for any other kind count is uninitialized (the
// original's defect), and VC7 reads it from the dword of the code's argument slot.
// The code is a WORD parameter: as a UINT the compare loads the whole dword into ebx.
int CTextRenderer::FindGlyphInRange(int kind, WORD code) {
	int result = -1;
	int count;
	switch (kind) {
	case 0:
		count = 0x56E - g_glyphRangeStart[0];
		break;
	case 1:
		count = g_glyphRangeStart[0] - g_glyphRangeStart[1];
		break;
	case 2:
		count = g_glyphRangeStart[3] - g_glyphRangeStart[2];
		break;
	case 3:
		count = g_glyphRangeStart[1] - g_glyphRangeStart[3];
		break;
	}
	for (int i = 0; i < count; i++) {
		if (code == g_fontCodes[g_glyphRangeStart[kind] + i].code) {
			result = g_glyphRangeStart[kind] + i;
			break;
		}
	}
	return result;
}

// Address: 0x0003C830
// Status: matching
// The glyph of a code above the ranges (a linear search of the first glyphs). A member:
// FillGlyph loads ecx with this; inline, so AddJapaneseGlyph expands it.
inline int CTextRenderer::FindGlyphAbove(WORD code) {
	int result = -1;
	for (int i = 0; i < g_glyphRangeStart[2]; i++) {
		if (code == g_fontCodes[i].code) {
			result = i;
			break;
		}
	}
	return result;
}

// Address: 0x0003C860
// Status: matching
// Single exit through a result local (with two returns the hint goes to eax);
// `code == entry` gives the original's compare operand order.
// The Latin glyph of a code: searches the width table outwards from the first guess.
int CTextRenderer::FindLatinGlyph(int hint, WORD code) {
	if (code >= 1 && code <= 4) return 0x9C + code - 1;   // port: the pad's symbols
	int result = -1;
	for (int i = 0; i < 0x9C; i++) {
		if (hint + i < 0x9C && code == g_latinWidths[hint + i].code) {
			result = i + hint;
			break;
		}
		if (hint - i > 0 && hint - i < 0x9C && code == g_latinWidths[hint - i].code) {   // port: a first guess past the table (0x9C on) read what is behind it
			result = hint - i;
			break;
		}
	}
	return result;
}

// Address: 0x0003C8D0
// Status: matching
// Sets the colour of the string index to one of eight, with its alpha:
// 0 black, 1 white (also the default), 2 red, 3 green, 4 blue, 5 yellow,
// 6 magenta, 7 cyan. The jump table gives the mapping; the white block is laid
// out last because case 1 shares it with the default.
void CTextRenderer::SetTextColour(int colour) {
	switch (colour) {
	case 0:
		this->colours[this->strIndex] = this->alphas[this->strIndex] << 24;
		break;
	case 2:
		this->colours[this->strIndex] = (this->alphas[this->strIndex] << 24) | 0xFF0000;
		break;
	case 3:
		this->colours[this->strIndex] = (this->alphas[this->strIndex] << 24) | 0xFF00;
		break;
	case 4:
		this->colours[this->strIndex] = (this->alphas[this->strIndex] << 24) | 0xFF;
		break;
	case 5:
		this->colours[this->strIndex] = (this->alphas[this->strIndex] << 24) | 0xFFFF00;
		break;
	case 6:
		this->colours[this->strIndex] = (this->alphas[this->strIndex] << 24) | 0xFF00FF;
		break;
	case 7:
		this->colours[this->strIndex] = (this->alphas[this->strIndex] << 24) | 0xFFFF;
		break;
	case 1:
	default:
		this->colours[this->strIndex] = (this->alphas[this->strIndex] << 24) | 0xFFFFFF;
		break;
	}
}

// Address: 0x001F8B20
FontSheet g_fontSheets[2] = {
	{ 4, 0, 512.0f, 0x169, 26.0f, 26.0f, 0x13, 0x13, 0.05078125f, 0.05078125f },
	{ 2, 4, 256.0f, 0x54, 21.0f, 34.0f, 0xc, 7, 0.08203125f, 0.1328125f }
};

// Address: 0x001F8B70
WORD g_codeRangeBounds[8] = { 0, 0x8240, 0x829f, 0x8340, 0x8890, 0x21, 0xa1, 0 };

// Address: 0x001F8B80
int g_glyphRangeStart[7] = { 0x553, 0x52f, 0x486, 0x4d9, 0, 0, 0x59 };

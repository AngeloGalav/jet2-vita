/* JSRF Decompilation: JSRF/Event/ActMan.cpp
CActMan, the manager that runs the main loop and owns the action tree, and
CActRoot, the root of that tree. Split from JSRF/Event/Action.cpp: the object
boundary at 0x00012210 is evidenced by register allocation in CActBase
callers of CActMan functions (docs/smilebit.md).

Definitions are not in address order. The compiler emits a function once its same-unit callees
are compiled, so this order gives the original's addresses (docs/layout.md):
Init, drawMany and the functions after CActRoot::CActRoot wait for callees defined after them.
The exact source order is not unique, only its result is checked.
*/

#include <stddef.h>
#include <math.h>
#include "Action.hpp"
#include "../Core/TickRate.hpp"
#include "ActSequence.hpp"
#include "../Sound/CTrtSoundXbox.hpp"
#include "../Sound/CTrtADXStreamManagerXbox.hpp"
#include "CFadeManager.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"
#include "../Input/PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../../MUSASHI/CManagerFactory.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../Stage/CSysTagManager.hpp"
#include "../Mission/RacePathManager.hpp"
#include "../Hud/Timer.hpp"
#include "../Player/PlayerHelpers.hpp"
#include "../Mission/CGizaProgress_MAYBE.hpp"
#include "../Menu/CPauseScreen.hpp"

// Locals of IdleSub: the graphics settings are read through GS(), a float
// setting truncated to the 0-255 colour channel, or GSF() as a float.
#define GS(x)  ((UINT)g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_##x))
#define GSF(x) (g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_##x))

void __cdecl setStartButtonStatesToZero();
ULONGLONG __cdecl rdtsc();
UINT __cdecl getVblankCount();
extern UINT  g_objectCount;
extern DWORD g_textureOps[4];

// The gamma ramp object
#include "../../MUSASHI/GraphicsCOMChild.hpp"

// The debug font (CMGameGLFont, MUSASHI/MGameGL.hpp)
#include "../../MUSASHI/CMGameGLFont.hpp"
void NetSettleAsk();                // Player/NetGhost.cpp: the floor under a player a test places, asked with the tick's queries

// Empty in this build (the empty body at 0x00011C90)
void DrawDebugExtras_MAYBE();

// port: hold start to skip (host/start.cpp HostSkipPrompt): while start is held in a scene, a ring with START in it in the
// bottom right corner of the picture (of the window in widescreen, as the HUD's right side) fills round from the top,
// "Hold START to skip" just left of it. The words are given to the text renderer before the frame is drawn (it draws
// its text with the frame), the ring is drawn over the frame.
extern "C" float HostSkipPrompt(float * fill);
float HudWindowDx(int side);   // Hud/HudEdge.hpp: how far out the window's edge on that side is from the 4:3 picture's
void drawText(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str);
float TextStringWidth(float scaleFactor, char * text);
struct FlatVertex { float x, y, z, rhw; D3DCOLOR colour; };
static const float SKIP_X = 596.0f, SKIP_Y = 436.0f, SKIP_OUTER = 18.0f, SKIP_INNER = 14.0f;

static void SkipPromptText() {
	float fill;
	float alpha = HostSkipPrompt(&fill);
	if (alpha <= 0.0f) return;
	DWORD colour = ((DWORD)(alpha * 255.0f) << 24) | 0xFFFFFF;
	static char label[] = "Hold START to skip";
	float right = HudWindowDx(1);   // from the window's right edge
	drawText(right + SKIP_X - SKIP_OUTER - 6.0f - TextStringWidth(0.6f, label), SKIP_Y - 9.0f, 1.1f, colour, 0.6f, 0.6f, label);
	drawText(right + SKIP_X - 12.0f, SKIP_Y - 5.0f, 1.1f, colour, 0.35f, 0.35f, "START");
}

// port: the free camera was just turned on or off (host/input.cpp)
extern "C" int HostFreeCam(void);
extern "C" float HostFreeCamNotice(void);
static void FreeCamText() {
	float alpha = HostFreeCamNotice();
	if (alpha <= 0.0f) return;
	static char on[] = "Free Camera On", off[] = "Free Camera Off";
	char * label = HostFreeCam() ? on : off;
	drawText(320.0f - TextStringWidth(0.6f, label) * 0.5f, 436.0f, 1.1f, ((DWORD)(alpha * 255.0f) << 24) | 0xFFFFFF, 0.6f, 0.6f, label);
}

// port: the chat of the online world (host/online.cpp), up the left edge of the picture from above the bottom: the line
// being typed, then the lines said, newest lowest. While a line is typed the ones said before can be scrolled back to, by
// rows (the wheel, the up and down keys, a finger on Android)
extern "C" int HostNetChatLine(int line, char * text, int size, float * alpha);
extern "C" int HostNetChatUp(int * asked, int * fresh);   // the rows it is up by; how many more were asked for and how many lines were said since the last time
extern "C" void HostNetChatGo(int up);
extern "C" int HostNetTyping(void);
extern "C" int HostNetChatName(int line, unsigned * colour);
extern "C" int HostNetCode(char * text, int size);
extern "C" int HostNetAnnounce(char * text, int size, float * alpha);
BOOL PauseSettingsOpen();   // Menu/PauseSettings.cpp
static const float NET_CHAT_WIDTH = 250.0f;   // of the 640 the picture is wide
static const float NET_CHAT_FOOT = 404.0f, NET_CHAT_ROW = 17.0f;
enum { NET_CHAT_ROWS = 12 };

// A line of the chat wrapped at its spaces to the chat's width (a word wider than that is cut). FALSE: no such line
struct NetChatRows {
	char  rows[8][256];
	int   starts[8];   // where in the line each begins
	int   count;
	float alpha;
};
static BOOL NetChatWrap(int line, NetChatRows * c) {
	char text[256];
	int got = HostNetChatLine(line, text, sizeof text, &c->alpha);
	c->count = 0;
	if (!got) return FALSE;
	char * rest = text;
	while (*rest != 0 && c->count < 8) {
		int fit = (int)strlen(rest);
		for (;;) {
			char held = rest[fit];
			rest[fit] = 0;
			float width = TextStringWidth(0.5f, rest);
			rest[fit] = held;
			if (width <= NET_CHAT_WIDTH || fit <= 1) break;
			int space = fit - 1;
			while (space > 0 && rest[space] != ' ') space--;
			fit = space > 0 ? space : fit - 1;
		}
		c->starts[c->count] = (int)(rest - text);
		memcpy(c->rows[c->count], rest, fit);
		c->rows[c->count++][fit] = 0;
		rest += fit;
		while (*rest == ' ') rest++;
	}
	// the typed line's cursor, its last character, is wrapped with the line whether it is shown or not (2: not
	// shown), so the rows do not change as it blinks
	if (got == 2 && c->count > 0) {
		size_t last = strlen(c->rows[c->count - 1]);
		if (last > 0) c->rows[c->count - 1][last - 1] = 0;
	}
	return TRUE;
}

static void NetChatText() {
	char text[256];
	float alpha;
	// how many players and bots are in the world, on the pause screen's page of the maps and none of its others. In the
	// middle of the picture at any shape (drawn before the chat's side is forced: the chat keeps to the window's left edge)
	CPauseScreen * pause = (CPauseScreen *)g_lpActMan->GetAction(eACTID_PAUSESCREEN);
	if (pause != NULL && pause->page == 0 && !PauseSettingsOpen() && HostNetCode(text, sizeof text)) {
		static char label[] = "ONLINE:";
		float labelWidth = TextStringWidth(0.5f, label), gap = 8.0f;
		float x = 320.0f - (labelWidth + gap + TextStringWidth(0.5f, text)) * 0.5f;
		drawText(x, 452.0f, 1.1f, 0xFFFFFFFF, 0.5f, 0.5f, label);
		drawText(x + labelWidth + gap, 452.0f, 1.1f, 0xFFFFA000, 0.5f, 0.5f, text);
	}
	// an admin's announcement (the server's say): large, in the middle of the picture's upper half, its rows wrapped
	// at the spaces, each over a dark copy of itself so that it reads on any stage
	if (HostNetAnnounce(text, sizeof text, &alpha)) {
		const float SCALE = 1.0f, WIDTH = 520.0f, ROW = 34.0f;
		char rows[6][256];
		int count = 0;
		char * rest = text;
		while (*rest != 0 && count < 6) {
			int fit = (int)strlen(rest);
			for (;;) {
				char held = rest[fit];
				rest[fit] = 0;
				float width = TextStringWidth(SCALE, rest);
				rest[fit] = held;
				if (width <= WIDTH || fit <= 1) break;
				int space = fit - 1;
				while (space > 0 && rest[space] != ' ') space--;
				fit = space > 0 ? space : fit - 1;
			}
			memcpy(rows[count], rest, fit);
			rows[count++][fit] = 0;
			rest += fit;
			while (*rest == ' ') rest++;
		}
		DWORD solid = (DWORD)(alpha * 255.0f) << 24;
		float top = 160.0f - (float)(count - 1) * ROW * 0.5f;   // (under the gauges of the top right corner)
		for (int row = 0; row < count; row++) {
			float x = 320.0f - TextStringWidth(SCALE, rows[row]) * 0.5f, at = top + (float)row * ROW;
			drawText(x + 2.0f, at + 2.0f, 1.1f, solid, SCALE, SCALE, rows[row]);
			drawText(x, at, 1.1f, solid | 0xFFD020, SCALE, SCALE, rows[row]);
		}
	}
	// how far up it is scrolled: no further than its oldest row at the top, and kept on the rows being read when another
	// line is said under them
	int asked, fresh, up = HostNetChatUp(&asked, &fresh), most = -1;
	NetChatRows c;
	if (!HostNetTyping()) up = 0;
	else if (up != 0 || asked != 0) {
		int rows = 0, under = NetChatWrap(0, &c) ? c.count : 0;
		for (int line = 1; NetChatWrap(line, &c); line++) {
			rows += c.count;
			if (up != 0 && line <= fresh) up += c.count;
		}
		most = rows + under - NET_CHAT_ROWS;
		up += asked;
		if (up > most) up = most;
		if (up < 0) up = 0;
	}
	if (HostNetTyping()) HostScreen("chat:open up=%d top=%d", up, up == most);   // (a flow waits for where it is)
	HostNetChatGo(up);
	float left = HudWindowDx(-1) + 24.0f;   // the chat is from the window's left edge
	int row = 0, hidden = up;
	for (int line = 0; row < NET_CHAT_ROWS; line++) {
		if (!NetChatWrap(line, &c)) {
			if (line == 0) continue;
			break;
		}
		DWORD colour = ((DWORD)(c.alpha * 255.0f) << 24) | (line == 0 ? 0xFFA000 : 0xFFFFFF);
		// the name of who said it, the line's first characters, is in that player's own colour (the server's)
		unsigned tint = 0;
		int named = line == 0 ? 0 : HostNetChatName(line, &tint);
		for (int i = c.count - 1; i >= 0 && row < NET_CHAT_ROWS; i--) {
			if (line != 0 && hidden > 0) {
				hidden--;
				continue;
			}
			float y = NET_CHAT_FOOT - NET_CHAT_ROW * (float)row++;
			int length = (int)strlen(c.rows[i]), own = named - c.starts[i];
			if (own > length) own = length;
			if (own <= 0) drawText(left, y, 1.1f, colour, 0.5f, 0.5f, c.rows[i]);
			else {
				char name[256];
				memcpy(name, c.rows[i], own);
				name[own] = 0;
				drawText(left, y, 1.1f, (colour & 0xFF000000) | (tint & 0xFFFFFF), 0.5f, 0.5f, name);
				if (own < length) drawText(left + TextStringWidth(0.5f, name), y, 1.1f, colour, 0.5f, 0.5f, c.rows[i] + own);
			}
		}
	}
}

// port: how much of the online world each gang holds (Hud/GangWar.cpp)
void NetGangHud();
void SpeedText();
void NetRaceHud();   // the online world's race (Mission/NetRace.cpp)
#ifdef PORT_DEV
void DevMenuTick();      // the test builds' menu (Menu/DevMenu.cpp)
void DevMenuOverlay();
#endif
void MenuKeyHints();   // the keys of a menu, for a player on the keyboard (Menu/MenuKeys.cpp)

// Flat shapes over the frame, in one colour each: FlatShapes first, then an arc of a ring about (x, y) from `from` to
// `to` (0 to 1 round from the top, clockwise), a disc if it has no inner radius. Each is drawn both ways round so
// neither winding is culled.
void FlatShapes() {
	for (UINT stage = 0; stage < 4; stage++) {
		if (g_texIndexPerStage[stage] != -1) {
			g_texIndexPerStage[stage] = -1;
			g_pMGameGLInterface->setTextureByIndex(stage, -1);
		}
	}
	if (g_alphaBlendEnabled != TRUE) {
		g_alphaBlendEnabled = TRUE;
		g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
	}
	g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
	g_pMGameGLInterface->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE, sizeof(FlatVertex));
}

void FlatArc(float x, float y, float inner, float outer, float from, float to, D3DCOLOR colour) {
	FlatVertex v[2 * 64 + 2];
	int segments = (int)((to - from) * 64.0f + 0.999f);
	if (segments < 1) return;
	for (int side = 0; side < 2; side++) {
		for (int i = 0; i <= segments; i++) {
			float a = (from + (to - from) * i / segments) * 6.2831853f - 1.5707963f;
			float c = cosf(a), s = sinf(a);
			FlatVertex out = { x + c * outer, y + s * outer, 0.0f, 1.0f, colour };
			FlatVertex in = { x + c * inner, y + s * inner, 0.0f, 1.0f, colour };
			v[2 * i + side] = out;
			v[2 * i + 1 - side] = in;
		}
		g_pMGameGLInterface->DrawTriangleStrip(v, 2 * segments + 2);
	}
}

static void SkipPromptRing() {
	float fill;
	float alpha = HostSkipPrompt(&fill);
	if (alpha <= 0.0f) return;
	FlatShapes();
	DWORD a = (DWORD)(alpha * 255.0f);
	const float x = SKIP_X + HudWindowDx(1);   // from the window's right edge
	FlatArc(x, SKIP_Y, SKIP_INNER, SKIP_OUTER, 0.0f, 1.0f, ((a * 0x50 / 255) << 24) | 0x000000);
	FlatArc(x, SKIP_Y, SKIP_INNER, SKIP_OUTER, 0.0f, fill, (a << 24) | 0xFFFFFF);
}

// Address: 0x00012210
// Status: matching
CActMan::CActMan(unsigned * instance, HWND window) {
	// params to CMusashi::Init()
	this->m_musashiWindow = window;
	this->m_musashiInstance = instance;

	// initialize musashi and inputs
	g_lpMusashi = new CMusashi();
	this->m_InitState = g_lpMusashi->Init(m_musashiInstance, m_musashiWindow);
	initInputs_MAYBE();

	// setup members
	this->m_lpCamRoot = 0x0;
	this->m_lplpCamPtr = &this->m_lpCamRoot;
	this->m_lpDrawRoot = 0x0;
	this->m_lplpDrawPtr = &this->m_lpDrawRoot;
	this->m_bUseFallbackBgColor = 0;
	this->m_BgColorFallback = 0;
	this->m_bCoveredPause = 0;
	this->m_bEvent = 0;
	this->m_bFreezeCam = 0;
	this->m_bUncoveredPause = 0;
	this->m_bCoveredPauseNextFrame = 0;
	this->m_bNoCoveredPauseNextFrame = 0;
	this->m_bEventNextFrame = 0;
	this->m_bNoEventNextFrame = 0;
	this->m_bFreezeCamNextFrame = 0;
	this->m_bNoFreezeCamNextFrame = 0;
	this->m_bUncoveredPauseNextFrame = 0;
	this->m_bNoUncoveredPauseNextFrame = 0;
	for (int i = 0; i < ACTID_CNT; i++) m_lpActTbl[i] = NULL; // clear acts
	for (int i = 0; i < GLOBAL_CNT; i++) m_Globals[i] = 0; // clear globals
	for (int i = 0; i < GLOBAL_CNT; i++) m_GlobalPointers[i] = NULL;
	this->m_bLogosStarted = 0;
	this->m_bFatal = 0;
	this->m_bDrawProfilingInfo = 0;
	this->m_bRunExtraDrawListCodeNoDemo_MAYBE = 1;
	this->m_dwAnimCount_MAYBE = 0;
	this->m_dwAnimStep_MAYBE = 0;
	this->m_DrawMode = eDRAWMODE_YES;
	this->unknown0x87C8 = 0;
	this->unknown0x87CC = 0;
	setVBlankCallback(NULL); // no custom vblank handler
	this->m_dwFrameCount_MAYBE = 0;
	this->m_dwActCount = 0;
	this->unknown0x87D8 = 0;

	// seed the RNGs
	SeedRandom(0x416c);
	g_fRng.seed(0x416c);

	this->unknown0x14 = 0;
	this->m_depthBufferKey0_MAYBE = g_textureSlots.CreateDepthBufferKey_MAYBE(0x200);
	this->m_depthBufferKey1_MAYBE = g_textureSlots.CreateDepthBufferKey_MAYBE(0x80);
}

// Address: 0x00012390
// Status: matching
CActMan::~CActMan() {
	g_textureSlots.ReleaseTexture(m_depthBufferKey0_MAYBE);
	g_textureSlots.ReleaseTexture(m_depthBufferKey1_MAYBE);

	if (m_lpActExecRoot) delete m_lpActExecRoot;
	if (g_lpMusashi) delete g_lpMusashi;
}

extern void HostGameEvent(const char * format, ...);   // host/log.cpp

// Address: 0x000123E0
// Status: matching
void CActMan::ActionExec() {
	LARGE_INTEGER startTime;
	LARGE_INTEGER endTime;
	QueryPerformanceCounter(&startTime);

	// Between 60 Hz frames only the actions made for the tick rate run: what the others registered on the last frame
	// (collisions, tags, talk and points) stays for them to meet, the queries go.
	if (!g_tick60) {
		TickRateResetQueries();
		NetSettleAsk();
		if (this->m_bCoveredPause) this->m_lpActExecRoot->recursiveExec0CoveredPause();
		else if (this->m_bEvent) this->m_lpActExecRoot->recursiveExec0Event();
		else if (this->m_bFreezeCam) this->m_lpActExecRoot->recursiveExec0FreezeCam();
		else if (this->m_bUncoveredPause) this->m_lpActExecRoot->recursiveExec0UncoveredPause();
		else this->m_lpActExecRoot->recursiveExec0Default();
		TickRateQueryObjects();
		if (this->m_bCoveredPause) this->m_lpActExecRoot->recursiveExec1CoveredPause();
		else if (this->m_bEvent) this->m_lpActExecRoot->recursiveExec1Event();
		else if (this->m_bFreezeCam) this->m_lpActExecRoot->recursiveExec1FreezeCam();
		else if (this->m_bUncoveredPause) this->m_lpActExecRoot->recursiveExec1UncoveredPause();
		else this->m_lpActExecRoot->recursiveExec1Default();
		QueryPerformanceCounter(&endTime);
		g_timer.calculateElapsedTime(&this->m_ExecPerfCount, startTime, endTime);
		return;
	}

	g_collisionManager.reset();
	NetSettleAsk();
	g_lpTagManager.resetSomeList();
	g_talkRegistry.ClearTriggers();
	g_pointRegistry.clearFieldsInSomeLinkedList();
	this->m_bRunSomeExtraDrawListCode = FALSE;

	// Phase 0, by game state (same precedence as drawOne)
	if (this->m_bCoveredPause) this->m_lpActExecRoot->recursiveExec0CoveredPause();
	else if (this->m_bEvent) this->m_lpActExecRoot->recursiveExec0Event();
	else if (this->m_bFreezeCam) this->m_lpActExecRoot->recursiveExec0FreezeCam();
	else if (this->m_bUncoveredPause) this->m_lpActExecRoot->recursiveExec0UncoveredPause();
	else {
		g_PortalManager.calledDuringExec0Default();
		g_TeleporterManager.calledDuringExec0Default();
		g_PlaneRegionManager.calledDuringExec0Default();
		g_BoxRegionManager.calledDuringExec0Default();
		g_DeathWarpManager.calledDuringExec0Default();
		g_routeSectionManager.calledDuringExec0Default();
		g_ChallengeRegionManager.calledDuringExec0Default();
		this->m_lpActExecRoot->recursiveExec0Default();
	}

	g_collisionManager.calledDuringExec();
	TickRateTraceHits();
	g_lpTagManager.calledDuringExec();
	g_talkRegistry.calledDuringExec();
	g_pointRegistry.calledDuringExec();
	g_ExitNameRegionManager.calledDuringExec();
	g_RacePathManager.calledDuringExec();
	g_CameraRegionManager.calledDuringExec();

	// Phase 1
	if (this->m_bCoveredPause) this->m_lpActExecRoot->recursiveExec1CoveredPause();
	else if (this->m_bEvent) this->m_lpActExecRoot->recursiveExec1Event();
	else if (this->m_bFreezeCam) this->m_lpActExecRoot->recursiveExec1FreezeCam();
	else if (this->m_bUncoveredPause) this->m_lpActExecRoot->recursiveExec1UncoveredPause();
	else this->m_lpActExecRoot->recursiveExec1Default();

	QueryPerformanceCounter(&endTime);
	g_timer.calculateElapsedTime(&this->m_ExecPerfCount, startTime, endTime);
}

// Inline helpers behind drawOne, drawTree1, sortDrawList and drawListSub,
// called directly by drawMany and drawSub too (no address of their own). Each
// calls the CActBase draw method for the current game state.

// Turn alpha blending on through the render state cache
static inline void setAlphaBlendOn() {
	if (g_alphaBlendEnabled != TRUE) {
		g_alphaBlendEnabled = TRUE;
		g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
	}
}

// Port: while a graphics setting is selected on the pause screen's settings (Menu/PauseSettings.cpp), the game is drawn
// behind them as in play, frozen, so that what the setting changes can be seen; the pause screen draws as it does.
BOOL PauseSettingsSeeThrough();
static inline BOOL coveredFor(CActMan * lpMan, CActBase * lpAct) {
	if (!lpMan->m_bCoveredPause) return FALSE;
	return !PauseSettingsSeeThrough() ||
	       (lpAct && (lpAct->m_ActID == eACTID_PAUSESCREEN || lpAct->m_ActID == eACTID_ROBOYMENUFULL));
}

static inline void drawListByMode(CActMan * lpMan, CActBase * lpAct, unsigned phase) {
	     if (coveredFor(lpMan, lpAct)) lpAct->DrawListCoveredPause(phase);
	else if (lpMan->m_bEvent         ) lpAct->DrawListEvent(phase);
	else if (lpMan->m_bFreezeCam     ) lpAct->DrawListFreezeCam(phase);
	else if (lpMan->m_bUncoveredPause) lpAct->DrawListUncoveredPause(phase);
	else                               lpAct->DrawListDefault(phase);
}

static inline void sortDrawListInline(CActMan * lpMan) {
	lpMan->SortListSub(0x00);
	lpMan->SortListSub(0x08);
	lpMan->SortListSub(0x10);
	lpMan->SortListSub(0x18);
}

static inline void drawOneInline(CActMan * lpMan, CActBase * lpAct, unsigned phase) {
	drawListByMode(lpMan, lpAct, phase);
	if (lpMan->m_bDrawChildren) StoreMatrix(lpMan->m_mParentMatrix);
}

static inline void drawTree1ByMode(CActMan * lpMan, CActBase * lpAct) {
	if (!lpAct) return;

	     if (coveredFor(lpMan, lpAct)) lpAct->drawTreeCoveredPause1();
	else if (lpMan->m_bEvent         ) lpAct->drawTreeEvent1();
	else if (lpMan->m_bFreezeCam     ) lpAct->drawTreeFreezeCam1();
	else if (lpMan->m_bUncoveredPause) lpAct->drawTreeUncoveredPause1();
	else                               lpAct->drawTreeDefault1();
}

static inline void drawTree2ByMode(CActMan * lpMan, CActBase * lpAct) {
	if (!lpAct) return;

	     if (coveredFor(lpMan, lpAct)) lpAct->drawTreeCoveredPause2();
	else if (lpMan->m_bEvent         ) lpAct->drawTreeEvent2();
	else if (lpMan->m_bFreezeCam     ) lpAct->drawTreeFreezeCam2();
	else if (lpMan->m_bUncoveredPause) lpAct->drawTreeUncoveredPause2();
	else                               lpAct->drawTreeDefault2();
}

// The draw-list walk of drawListSub, after its filter selection
static inline void drawManyByMode(
	CActMan * lpMan,
	eACTFLAG  flagFilterAny1,
	int       drawArg1,
	int       drawArg2,
	eACTFLAG  flagFilterAll,
	unsigned  otherBitfieldFilterAny,
	eACTFLAG  flagFilterNone,
	eACTFLAG  flagFilterAny2
) {
	CActBase * head = lpMan->m_lpDrawRoot;
	if (!head) return;

	     if (coveredFor(lpMan, NULL)) head->drawManyCoveredPause  (flagFilterAny1, drawArg1, drawArg2, flagFilterAll, otherBitfieldFilterAny, flagFilterNone, flagFilterAny2);
	else if (lpMan->m_bEvent         ) head->drawManyEvent         (flagFilterAny1, drawArg1, drawArg2, flagFilterAll, otherBitfieldFilterAny, flagFilterNone, flagFilterAny2);
	else if (lpMan->m_bFreezeCam     ) head->drawManyFreezeCam     (flagFilterAny1, drawArg1, drawArg2, flagFilterAll, otherBitfieldFilterAny, flagFilterNone, flagFilterAny2);
	else if (lpMan->m_bUncoveredPause) head->drawManyUncoveredPause(flagFilterAny1, drawArg1, drawArg2, flagFilterAll, otherBitfieldFilterAny, flagFilterNone, flagFilterAny2);
	else                               head->drawManyDefault       (flagFilterAny1, drawArg1, drawArg2, flagFilterAll, otherBitfieldFilterAny, flagFilterNone, flagFilterAny2);
}

// Address: 0x00012580
// Status: matching
void CActMan::drawOne(CActBase * lpAct, unsigned phase) {
	drawOneInline(this, lpAct, phase);
}

// Address: 0x00012C10
// Status: matching
void CActMan::Init() {
	m_lpActExecRoot = NULL;
	if (m_InitState >= 0) {
		m_lpActExecRoot = new CActRoot(NULL, eACTID_NOTINDEXED, eACTFLAG_NONE);
	}
}

// CMGameGL slots drawMany uses that CMGameGL.hpp leaves untyped

// Address: 0x00012C80
// Status: matching
// Runs the 14 draw passes of drawFuncArgs over the draw list for the current
// camera. Passes with flag bits 0xC000 are stencil passes (probably shadows):
// lighting off, drawn with arg1 and then, after +0x190, with arg2, and
// only when enabled (m_bRunSomeExtraDrawListCode once the demo initializer
// exists, m_bRunExtraDrawListCodeNoDemo_MAYBE before). When bTranslated is set, each pass is drawn
// once as is and once more under the camera's m_vSomeTranslation.
// The enable test is written as an || of two && terms: a ternary or an
// if/else on a BOOL compiles to one shared test instead of two compares.
void CActMan::drawMany(eACTFLAG flagFilterAll, BOOL bTranslated) {
	this->m_lpDrawSortRoot  = NULL;
	this->m_lplpDrawSortPtr = &g_lpActMan->m_lpDrawSortRoot;

	for (UINT i = 0; i < 14; i++) {
		if (g_specularEnable != FALSE) {
			g_specularEnable = FALSE;
			g_pMGameGLInterface->setSpecularEnable(FALSE);
		}
		if (drawFuncArgs[i].flagFilterAny & 0x3bb8) {
			setAlphaBlendOn();
		} else if (g_alphaBlendEnabled != FALSE) {
			g_alphaBlendEnabled = FALSE;
			g_pMGameGLInterface->setAlphaBlendEnabled(FALSE);
		}

		if (drawFuncArgs[i].flagFilterAny & 0xc000) {
			// stencil pass
			CActBase * lpDemoInit = g_lpActMan->m_lpActTbl[eACTID_DEMOINITIALIZER];
			if (!((lpDemoInit == NULL && this->m_bRunExtraDrawListCodeNoDemo_MAYBE) ||
			      (lpDemoInit != NULL && this->m_bRunSomeExtraDrawListCode))) continue;
			if (g_lighting != FALSE) {
				g_lighting = FALSE;
				g_pMGameGLInterface->setLighting(FALSE);
			}
			if (g_lightBasePtr == NULL) continue;

			if (drawFuncArgs[i].flagFilterAny & 0x4000)
				g_pMGameGLInterface->setDiffuseVertexData(g_lightBasePtr->diffuseVertexData1);
			else
				g_pMGameGLInterface->setDiffuseVertexData(g_lightBasePtr->diffuseVertexData2);
			if (g_pMGameGLInterface->setReverseCull(TRUE) < 0) continue;
			g_pMGameGLInterface->SetAlphaBlendState();

			if (bTranslated) {
				this->drawListSub(drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg1, -1,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, eACTFLAG_CAMERA, eACTFLAG_NONE);
				PushMatrix();
				SetTranslateTransformedCoord(this->m_pCurrentDraw->m_vSomeTranslation);
				this->drawListSub(drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg1, -1,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, eACTFLAG_CAMERA, eACTFLAG_CAMERA);
				PopMatrix();
			} else {
				this->drawListSub(drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg1, -1,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, eACTFLAG_NONE, eACTFLAG_NONE);
			}

			if (g_pMGameGLInterface->SetStencilDecrementState() < 0) continue;

			if (bTranslated) {
				this->drawListSub(drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg2, -1,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, eACTFLAG_CAMERA, eACTFLAG_NONE);
				PushMatrix();
				SetTranslateTransformedCoord(this->m_pCurrentDraw->m_vSomeTranslation);
				this->drawListSub(drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg2, -1,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, eACTFLAG_CAMERA, eACTFLAG_CAMERA);
				PopMatrix();
			} else {
				this->drawListSub(drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg2, -1,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, eACTFLAG_NONE, eACTFLAG_NONE);
			}

			if (g_texIndexPerStage[0] != -1) {
				g_texIndexPerStage[0] = -1;
				g_pMGameGLInterface->setTextureByIndex(0, -1);
			}
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}

			if (drawFuncArgs[i].flagFilterAny & 0x4000) {
				if (g_lightBasePtr->diffuseVertexData1 == g_lightBasePtr->diffuseVertexData2 &&
				           g_lightBasePtr->specular1_MAYBE == g_lightBasePtr->specular2_MAYBE) {
					RECT all;
					all.left   = -1;
					all.right  = -1;
					all.top    = -1;
					all.bottom = -1;
					g_pMGameGLInterface->DrawScreenQuad(&all);
					g_pMGameGLInterface->setStencilEnable(TRUE);
					g_pMGameGLInterface->setStencilSettings(0, 0x207, 1);
				} else {
					g_pMGameGLInterface->DrawScreenQuad(NULL);
					g_pMGameGLInterface->clear(2);
				}
			} else {
				g_pMGameGLInterface->DrawScreenQuad(NULL);
				g_pMGameGLInterface->setStencilEnable(FALSE);
				g_pMGameGLInterface->setStencilSettings(0x1e00, 0x200, 1);
			}
		} else {
			if (g_lighting != TRUE) {
				g_lighting = TRUE;
				g_pMGameGLInterface->setLighting(TRUE);
			}
			setAlphaBlendOn();
			if (bTranslated) {
				drawManyByMode(this, drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg1, drawFuncArgs[i].arg2,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, eACTFLAG_NONE, eACTFLAG_NONE);
				PushMatrix();
				SetTranslateTransformedCoord(this->m_pCurrentDraw->m_vSomeTranslation);
				drawManyByMode(this, drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg1, drawFuncArgs[i].arg2,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, (eACTFLAG)0x200000, eACTFLAG_NONE);
				PopMatrix();
			} else {
				this->drawListSub(drawFuncArgs[i].flagFilterAny, drawFuncArgs[i].arg1, drawFuncArgs[i].arg2,
					flagFilterAll, this->m_pCurrentDraw->m_dwDrawChildMask, eACTFLAG_NONE, eACTFLAG_NONE);
			}
		}
	}
}

// Address: 0x000125E0
// Status: matching
void CActMan::drawListSub(
	eACTFLAG flagFilterAny1,
	int      drawArg1,
	int      drawArg2,
	eACTFLAG flagFilterAll,
	unsigned otherBitfieldFilterAny,
	eACTFLAG flagFilterNone,
	eACTFLAG flagFilterAny2
) {
	eACTFLAG filterNone;
	eACTFLAG filterAny2;

	// Pick the exclusion/inclusion filters for the draw pass from the two flags
	if (flagFilterNone) {
		if (flagFilterAny2) {
			filterNone = (eACTFLAG)0x200000;
			filterAny2 = eACTFLAG_NONE;
		} else {
			filterNone = eACTFLAG_NONE;
			filterAny2 = eACTFLAG_NONE;
		}
	} else {
		filterNone = eACTFLAG_NONE;
		filterAny2 = (eACTFLAG)0x80000;
	}

	drawManyByMode(this, flagFilterAny1, drawArg1, drawArg2, flagFilterAll, otherBitfieldFilterAny, filterNone, filterAny2);
}

// Address: 0x00012680
// Status: matching
void CActMan::drawTree1(CActBase * lpAct) {
	drawTree1ByMode(this, lpAct);
}

// Address: 0x000126D0
// Status: matching
void CActMan::setCoveredPauseNextFrame(BOOL bVal) {
	if (bVal) m_bCoveredPauseNextFrame = TRUE;
	else      m_bNoCoveredPauseNextFrame = TRUE;
}

// Address: 0x000126F0
// Status: matching
void CActMan::setEventNextFrame(BOOL bVal) {
	if (bVal) m_bEventNextFrame = TRUE;
	else      m_bNoEventNextFrame = TRUE;
}

// Address: 0x00012710
// Status: matching
void CActMan::setFreezeCamNextFrame(BOOL bVal) {
	if (bVal) m_bFreezeCamNextFrame = TRUE;
	else      m_bNoFreezeCamNextFrame = TRUE;
}

// Address: 0x00012730
// Status: matching
void CActMan::setUncoveredPauseNextFrame(BOOL bVal) {
	if (bVal) m_bUncoveredPauseNextFrame = TRUE;
	else      m_bNoUncoveredPauseNextFrame = TRUE;
}

// Address: 0x00012750
// Status: matching
void CActMan::DrawChildren() {
	this->m_bDrawChildren = TRUE;
}

// Address: 0x00012760
// Status: matching
void CActMan::DrawSkip() {
	this->m_bSkipDraw = TRUE;
}

// Address: 0x00012770
// Status: matching
void CActMan::Fatal() {
	m_bFatal = TRUE;
	FadeOutMusic(0);
	StopAllSounds();
	
	HANDLE hFile = CreateFile(
		"Z:\\Media\\Cache\\JSRF_FATAL.ERR",
		GENERIC_WRITE,
		0,
		NULL,
		CREATE_ALWAYS,
		FILE_FLAG_NO_BUFFERING,
		NULL
	);

	if (hFile != INVALID_HANDLE_VALUE) {
		CloseHandle(hFile);
	}
}

// Address: 0x000127B0
// Status: matching
void CActMan::SetDrawMode(eDRAWMODE Mode) {
	this->m_DrawMode = Mode;
}

// Address: 0x000127C0
// Status: matching
void CActMan::SetGlobal(eGLOBAL Index, DWORD dwVal) {
	// port: the flight recorder (host/log.cpp) keeps each change of a global
	if (this->m_Globals[Index] != dwVal) HostGameEvent("global %x: %lx -> %lx", (unsigned)Index, (unsigned long)this->m_Globals[Index], (unsigned long)dwVal);
	this->m_Globals[Index] = dwVal;
	if (dwVal == 0) this->m_GlobalPointers[Index] = NULL;   // a slot cleared the old way holds no pointer either
}

// Address: 0x000127E0
// Status: matching
DWORD CActMan::GetGlobal(eGLOBAL Index) {
	return this->m_Globals[Index];
}

// A global that holds a pointer: kept whole beside the number (its low 32 bits, which a test for zero reads)
void CActMan::SetGlobalPointer(eGLOBAL Index, void * p) {
	this->m_GlobalPointers[Index] = p;
	this->m_Globals[Index] = (DWORD)(size_t)p;
}

void * CActMan::GetGlobalPointer(eGLOBAL Index) {
	return this->m_GlobalPointers[Index];
}

// Address: 0x000127F0
// Status: matching
void CActMan::InsertDrawList(CActBase * lpAct) {
	if (lpAct->m_ActFlag & eACTFLAG_CAMERACHILD) {
		lpAct->m_lpDrawNext = NULL;
		lpAct->m_lplpDrawBeforePtr = NULL;
		lpAct->m_lplplpDrawLastPtr = NULL;
		return;
	}

	// port: the links are the 32-bit pointer members of the x64 build (tools/x64rewrite.py)
	CDrawBase * __ptr32 * __ptr32 * lplplpDrawPtr = (lpAct->m_ActFlag & eACTFLAG_CAMERA) ?
		&m_lplpCamPtr : (CDrawBase * __ptr32 * __ptr32 *)&m_lplpDrawPtr;

	lpAct->m_lplpDrawBeforePtr = (CActBase * __ptr32 *)*lplplpDrawPtr;
	**lplplpDrawPtr = (CDrawBase*)lpAct;
	*lplplpDrawPtr = (CDrawBase * __ptr32 *)&lpAct->m_lpDrawNext;
	lpAct->m_lpDrawNext = NULL;
	lpAct->m_lplplpDrawLastPtr = (CActBase * __ptr32 * __ptr32 *)lplplpDrawPtr;
}

// Address: 0x00012840
// Status: matching
void CActMan::DeleteDrawList(CActBase * lpAct) {
	if (!lpAct->m_lplplpDrawLastPtr) return;
	*lpAct->m_lplpDrawBeforePtr = lpAct->m_lpDrawNext;

	if (lpAct->m_lpDrawNext) {
		lpAct->m_lpDrawNext->m_lplpDrawBeforePtr = lpAct->m_lplpDrawBeforePtr;
		return;
	}

	*lpAct->m_lplplpDrawLastPtr = lpAct->m_lplpDrawBeforePtr;
}

// Address: 0x00012870
// Status: matching
void CActMan::InsertActionExecList(eACTID ActID, CActBase * lpAct) {
	if (0 <= ActID && ActID < eACTID_CNT) {
		HostGameEvent("action %x made", (unsigned)ActID);   // port: the flight recorder (host/log.cpp)
		this->m_lpActTbl[ActID] = lpAct;
	}
}

// Address: 0x00012890
// Status: matching
void CActMan::FreeActID(eACTID ActID) {
	if (0 <= ActID && this->m_lpActTbl[ActID] != NULL) {
		HostGameEvent("action %x gone", (unsigned)ActID);   // port: the flight recorder (host/log.cpp)
		this->m_lpActTbl[ActID] = NULL;
	}
}

// Address: 0x000128C0
// Status: matching
CActBase * CActMan::GetAction(eACTID ActID) {
	return 0 <= ActID ? this->m_lpActTbl[ActID] : NULL;
}

// Address: 0x000128E0
// Status: matching
int CActMan::GetFreeActionID(eACTID Min, eACTID Max) {
	if (Min <= Max) do
		if (this->m_lpActTbl[Min] == NULL) return Min;
		else                               Min = eACTID(Min + 1);
	while (Min <= Max);

	return -1;
}

// Address: 0x00012910
// Status: matching
BOOL CActMan::ActionIDAvail(eACTID ActID) {
	return this->m_lpActTbl[ActID] == NULL;
}

// Address: 0x00012930
// Status: matching
void CActMan::SwapActID(eACTID ActID1, eACTID ActID2) {
	CActBase * tmp           = this->m_lpActTbl[ActID1];
	this->m_lpActTbl[ActID1] = this->m_lpActTbl[ActID2];
	this->m_lpActTbl[ActID2] = tmp;

	if (this->m_lpActTbl[ActID1] != NULL) this->m_lpActTbl[ActID1]->m_ActID = ActID1;
	if (this->m_lpActTbl[ActID2] != NULL) this->m_lpActTbl[ActID2]->m_ActID = ActID2;
}

// Address: 0x00012980
// Status: matching
void CActMan::ClearScreen() {
	g_pMGameGLInterface->setClearColour(this->m_BgColor);
	g_pMGameGLInterface->setViewport(NULL);
	g_pMGameGLInterface->clear(0xFFFFFFFF);
}

// Address: 0x000129B0
// Status: matching
void CActMan::EnableSomeExtraDrawListCode() {
	this->m_bRunSomeExtraDrawListCode = TRUE;
}

// Address: 0x000129C0
// Status: matching
void CActMan::SetLogosStarted(BOOL bVal) {
	this->m_bLogosStarted = bVal;
}

// Address: 0x000129D0
// Status: matching
void CActMan::initSortDrawList() {
	this->m_lpDrawSortRoot  = NULL;
	this->m_lplpDrawSortPtr = &g_lpActMan->m_lpDrawSortRoot;
}

// Address: 0x000129F0
// Status: matching
CActBase * CActMan::getSortList() {
	return this->m_lpDrawSortRoot;
}

// Address: 0x00012A00
// Status: matching
void CActMan::InsertDrawSortList(CActBase * lpAct) {
	lpAct->m_lpZSort         = NULL;
	*this->m_lplpDrawSortPtr = lpAct;
	this->m_lplpDrawSortPtr  = &lpAct->m_lpZSort;
}

// Address: 0x000131A0
// Status: matching
void CActMan::sortDrawList() {
	sortDrawListInline(this);
}

// Address: 0x00012A20
// Status: matching
// One pass of the radix sort behind sortDrawList: distribute the sort list
// into 256 bins by one byte of m_dwZSort, then chain the bins back together
// from bin 255 down to bin 0.
// The shift count is a full 32-bit parameter: the original loads it with a
// plain mov and shifts by cl. An unsigned char parameter
// adds a movzx, which also moves the loop alignment padding.
void CActMan::SortListSub(DWORD dwSortKeyBitOffset) {
	// empty every bin; each bin's tail pointer starts at its root
	for (int i = 0; i < 256; i++) {
		this->m_lpDrawSortBinRoots[i]  = NULL;
		this->m_lplpDrawSortBinPtrs[i] = &this->m_lpDrawSortBinRoots[i];
	}

	// distribute the list into the bins, keeping each bin in list order
	CActBase * lpAct = this->m_lpDrawSortRoot;
	while (lpAct != NULL) {
		unsigned uBin = (lpAct->m_dwZSort >> dwSortKeyBitOffset) & 0xff;
		*this->m_lplpDrawSortBinPtrs[uBin] = lpAct;
		CActBase * __ptr32 * lplpNext = &lpAct->m_lpZSort;   // port: a 32-bit link (x64)
		lpAct = *lplpNext;
		*lplpNext = NULL;
		this->m_lplpDrawSortBinPtrs[uBin] = lplpNext;
	}

	// chain the non-empty bins back into the sort list
	this->m_lpDrawSortRoot  = NULL;
	this->m_lplpDrawSortPtr = &this->m_lpDrawSortRoot;
	for (int i = 255; i >= 0; i--) {
		if (this->m_lpDrawSortBinRoots[i] != NULL) {
			*this->m_lplpDrawSortPtr = this->m_lpDrawSortBinRoots[i];
			this->m_lplpDrawSortPtr  = this->m_lplpDrawSortBinPtrs[i];
		}
	}
}

// Address: 0x00012AC0
// Status: matching
void CActMan::SetFallbackBgColor(D3DCOLOR Color, BOOL bUseFallback) {
	this->m_bUseFallbackBgColor = bUseFallback;
	this->m_BgColorFallback     = Color;
}

// Address: 0x00012AE0
// Status: matching
CActRoot::CActRoot(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	initFileManager(this);
	new CActSequence(this, eACTID_ACTSEQUENCE, eACTFLAG_NONE);
	new CTrtSoundXbox(this, eACTID_SOUNDMANAGER, eACTFLAG_NONE);
	new CTrtADXStreamManagerXbox(this, eACTID_ADXSTREAMMANAGER, eACTFLAG_NONE);
	new CFadeManager(NULL, eACTID_FADEMANAGER, eACTFLAG_CAMERA);
}

// Address: 0x00012BE0
// Status: matching
CActRoot::~CActRoot() {
}

// Address: 0x00012BF0
// Status: matching
// CActMan::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000131D0
// Status: matching
// CActRoot::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000131F0
// Status: matching
// The camera loops test m_pCurrentDraw (a while loop, even inside the phase 1
// guard). The helpers take their own parameters (sortDrawListInline(g_lpActMan)
// gives `mov ecx,[g]; mov edi,ecx`).
// Draws the camera list in four phases:
//  1. cameras flagged eACTFLAG_DRAWFIRST; if any drew children, the render
//     target is reset to the back buffer and cleared afterwards;
//  2. the remaining cameras with phase argument 0x13;
//  3. the same cameras again with phase argument 0x14;
//  4. cameras flagged eACTFLAG_NODRAWPHASE2, sorted by m_dwZSort, fog off;
// then the plain draw list. Some camera draws call drawOne/drawTree1, others
// the helpers behind them.
extern "C" void HostEndScene(void);   // host/device.cpp

void CActMan::drawSub() {
	BOOL bDrewFirst = FALSE;
	CDrawBase * lpCam;

	// Phase 1: cameras that draw before everything else
	this->m_pCurrentDraw = this->m_lpCamRoot;
	if (this->m_lpCamRoot != NULL) {
		while (this->m_pCurrentDraw != NULL) {
			if (this->m_pCurrentDraw->m_ActFlag & eACTFLAG_DRAWFIRST) {
				this->m_CurrentDrawActID     = this->m_pCurrentDraw->m_ActID;
				this->m_CurrentDrawSomeActID = this->m_pCurrentDraw->m_SomeActID;
				IdentityMatrix();
				setAlphaBlendOn();
				this->m_bDrawChildren = FALSE;
				drawOneInline(this, this->m_pCurrentDraw, 0x13);
				if (this->m_bDrawChildren) {
					bDrewFirst = TRUE;
					if (g_pMGameGLInterface->return0() >= 0) {
						this->drawMany((eACTFLAG)0x800000, FALSE);
						setAlphaBlendOn();
						drawTree2ByMode(this, this->m_pCurrentDraw->m_lpChild);
						setAlphaBlendOn();
						this->m_bDrawChildren = FALSE;
						this->drawOne(this->m_pCurrentDraw, 0x14);
						if (this->m_bDrawChildren) this->drawTree1(this->m_pCurrentDraw->m_lpChild);
						g_pMGameGLInterface->ReturnZeroAlt();
					}
				}
			}
			this->m_pCurrentDraw = (CDrawBase *)this->m_pCurrentDraw->m_lpDrawNext;
		}

		// a camera drew to its own target: back to the back buffer, cleared
		if (bDrewFirst) {
			if (g_texIndex != -1) {
				g_texIndex = -1;
				g_pMGameGLInterface->setRenderTargetFromArray(-1);
			}
			g_pMGameGLInterface->setClearColour(this->m_BgColor);
			g_pMGameGLInterface->setViewport(NULL);
			g_pMGameGLInterface->clear(0xffffffff);
		}
	}

	// Phase 2: the remaining cameras
	this->m_pCurrentDraw = this->m_lpCamRoot;
	while (this->m_pCurrentDraw != NULL) {
		this->m_CurrentDrawActID     = this->m_pCurrentDraw->m_ActID;
		this->m_CurrentDrawSomeActID = this->m_pCurrentDraw->m_SomeActID;
		IdentityMatrix();
		if (!(this->m_pCurrentDraw->m_ActFlag & (eACTFLAG_DRAWFIRST | eACTFLAG_NODRAWPHASE2))) {
			setAlphaBlendOn();
			this->m_bDrawChildren = FALSE;
			drawOneInline(this, this->m_pCurrentDraw, 0x13);
			if (this->m_bDrawChildren &&
			    g_pMGameGLInterface->return0() >= 0) {
				eACTFLAG flags = this->m_pCurrentDraw->m_ActFlag;
				if (!(flags & eACTFLAG_SKIPDRAWINGSOMETHING)) {
					if (flags & 0x100000) this->drawMany(eACTFLAG_NONE, TRUE);
					else                  this->drawMany(eACTFLAG_NONE, FALSE);
				}
				setAlphaBlendOn();
				drawTree2ByMode(this, this->m_pCurrentDraw->m_lpChild);
				g_pMGameGLInterface->ReturnZeroAlt();
			}
		}
		this->m_pCurrentDraw = (CDrawBase *)this->m_pCurrentDraw->m_lpDrawNext;
	}
	if (g_texIndex != -1) {
		g_texIndex = -1;
		g_pMGameGLInterface->setRenderTargetFromArray(-1);
	}

	if (g_pMGameGLInterface->return0() < 0) return;

	// Phase 3: the same cameras, second pass
	this->m_pCurrentDraw = this->m_lpCamRoot;
	while (this->m_pCurrentDraw != NULL) {
		this->m_CurrentDrawActID     = this->m_pCurrentDraw->m_ActID;
		this->m_CurrentDrawSomeActID = this->m_pCurrentDraw->m_SomeActID;
		if (!(this->m_pCurrentDraw->m_ActFlag & (eACTFLAG_DRAWFIRST | eACTFLAG_NODRAWPHASE2))) {
			this->m_bDrawChildren = FALSE;
			drawOneInline(this, this->m_pCurrentDraw, 0x14);
			if (this->m_bDrawChildren) drawTree1ByMode(this, this->m_pCurrentDraw->m_lpChild);
		}
		this->m_pCurrentDraw = (CDrawBase *)this->m_pCurrentDraw->m_lpDrawNext;
	}

	// Collect the cameras kept out of phases 2 and 3 and sort them by
	// m_dwZSort (initSortDrawList and InsertDrawSortList written out,
	// sortDrawList inline)
	this->m_pCurrentDraw    = this->m_lpCamRoot;
	this->m_lpDrawSortRoot  = NULL;
	this->m_lplpDrawSortPtr = &g_lpActMan->m_lpDrawSortRoot;
	UINT nSorted = 0;
	while (this->m_pCurrentDraw != NULL) {
		lpCam = this->m_pCurrentDraw;
		if (lpCam->m_ActFlag & eACTFLAG_NODRAWPHASE2) {
			CActMan * lpMan = g_lpActMan;
			lpCam->m_lpZSort         = NULL;
			*lpMan->m_lplpDrawSortPtr = lpCam;
			nSorted++;
			lpMan->m_lplpDrawSortPtr  = &lpCam->m_lpZSort;
		}
		this->m_pCurrentDraw = (CDrawBase *)this->m_pCurrentDraw->m_lpDrawNext;
	}
	sortDrawListInline(g_lpActMan);

	// port: the scene is drawn, and what is laid over it follows (host/device.cpp: the render scale and HDR are the scene's)
	HostEndScene();

	// Phase 4: the sorted cameras, with fog off
	if (nSorted > 0) {
		g_pMGameGLInterface->clear(3);
		BOOL bFog = g_fogEnable;
		if (g_fogEnable != FALSE) {
			g_fogEnable = FALSE;
			g_pMGameGLInterface->setFogEnable(FALSE);
		}
		this->m_pCurrentDraw = (CDrawBase *)g_lpActMan->m_lpDrawSortRoot;
		while (this->m_pCurrentDraw != NULL) {
			this->m_CurrentDrawActID     = this->m_pCurrentDraw->m_ActID;
			this->m_CurrentDrawSomeActID = this->m_pCurrentDraw->m_SomeActID;
			IdentityMatrix();
			setAlphaBlendOn();
			this->m_bDrawChildren = FALSE;
			drawOneInline(this, this->m_pCurrentDraw, 0x13);
			if (this->m_bDrawChildren) {
				if (!(this->m_pCurrentDraw->m_ActFlag & eACTFLAG_SKIPDRAWINGSOMETHING))
					this->drawMany(eACTFLAG_NONE, FALSE);
				setAlphaBlendOn();
				this->m_bDrawChildren = FALSE;
				this->drawOne(this->m_pCurrentDraw, 0x14);
				if (this->m_bDrawChildren) this->drawTree1(this->m_pCurrentDraw->m_lpChild);
			}
			this->m_pCurrentDraw = (CDrawBase *)this->m_pCurrentDraw->m_lpZSort;
		}
		if (g_fogEnable != bFog) {
			g_fogEnable = bFog;
			g_pMGameGLInterface->setFogEnable(bFog);
		}
	}

	// The plain draw list
	if (this->m_lpDrawRoot != NULL) {
		setAlphaBlendOn();
		this->drawListSub((eACTFLAG)0x20000, 0, 0, eACTFLAG_NONE, 1, eACTFLAG_NONE, eACTFLAG_NONE);
	}
	g_pMGameGLInterface->ReturnZeroAlt();
}

// Address: 0x00013930
// Status: matching
// Draws one frame: reset the render target and the cached render states,
// clear, draw the trees unless this frame is skipped, then record the
// performance counters and the time the frame took.
void CActMan::draw() {
	LARGE_INTEGER start;
	LARGE_INTEGER end;
	QueryPerformanceCounter(&start);

	g_pMGameGLInterface->setRenderTargetFromArray(-1);
	g_texIndex = -1;
	g_pMGameGLInterface->setClearColour(this->m_BgColor);
	g_pMGameGLInterface->setViewport(NULL);
	g_pMGameGLInterface->clear(0xffffffff);

	for (UINT stage = 0; stage < 4; stage++) {
		g_texIndexPerStage[stage] = -1;
		g_pMGameGLInterface->setTextureByIndex(stage, -1);
	}
	g_pMGameGLInterface->setAlphaBlendEnabled(FALSE);
	g_alphaBlendEnabled = FALSE;
	g_pMGameGLInterface->setSpecularEnable(FALSE);
	g_specularEnable = FALSE;
	g_pMGameGLInterface->setTexCoordIndex(0, 0);
	g_pMGameGLInterface->setTexCoordIndex(1, 1);
	g_pMGameGLInterface->setTexCoordIndex(2, 2);
	g_pMGameGLInterface->setTexCoordIndex(3, 3);

	if (!this->m_bSkipDraw) {
#ifdef PORT_DEV
		DevMenuOverlay();
#endif
		SkipPromptText();
		FreeCamText();
		NetChatText();
		NetGangHud();
		SpeedText();
		NetRaceHud();
		MenuKeyHints();
		this->drawSub();
		SkipPromptRing();
	}

	g_pMGameGLInterface->getPerfCounters(&this->m_PerfCounters);
	QueryPerformanceCounter(&end);
	g_timer.calculateElapsedTime(&this->m_DrawPerfCount, start, end);
}

extern "C" int HostSkipDraw(void);   // host/device.cpp
extern "C" void HostNetTick(void);   // host/input.cpp: a network session waits here for every player's pad of the tick
void NetGhostsTick();                // Player/NetGhost.cpp: the other players of a network game
void NetGraffitiTick();              // Graffiti/NetGraffiti.cpp: and what they sprayed

// Address: 0x00013A80
// Status: matching
void CActMan::IdleSub() {
	TickRateBegin();
	// Apply the state changes requested last frame. Each change zeroes the
	// start button states so the press that caused it is not seen again.
	// Above 60 Hz at the start of a 60 Hz frame alone (g_tick60): the ticks of a frame run in one state, as the Xbox's
	// frame does, and the first one, which runs every action, registers the stage, objects and triggers for that state
	// before anything moves (a scene ending on another tick left the player without ground until the next frame).
	if (g_tick60) {
		if (m_bCoveredPauseNextFrame)     { setStartButtonStatesToZero(); m_bCoveredPause   = TRUE;  }
		if (m_bNoCoveredPauseNextFrame)   { setStartButtonStatesToZero(); m_bCoveredPause   = FALSE; }
		if (m_bEventNextFrame)            { setStartButtonStatesToZero(); m_bEvent          = TRUE;  }
		if (m_bNoEventNextFrame)          { setStartButtonStatesToZero(); m_bEvent          = FALSE; }
		if (m_bFreezeCamNextFrame)        { setStartButtonStatesToZero(); m_bFreezeCam      = TRUE;  }
		if (m_bNoFreezeCamNextFrame)      { setStartButtonStatesToZero(); m_bFreezeCam      = FALSE; }
		if (m_bUncoveredPauseNextFrame)   { setStartButtonStatesToZero(); m_bUncoveredPause = TRUE;  }
		if (m_bNoUncoveredPauseNextFrame) { setStartButtonStatesToZero(); m_bUncoveredPause = FALSE; }
		m_bCoveredPauseNextFrame     = FALSE;
		m_bNoCoveredPauseNextFrame   = FALSE;
		m_bEventNextFrame            = FALSE;
		m_bNoEventNextFrame          = FALSE;
		m_bFreezeCamNextFrame        = FALSE;
		m_bNoFreezeCamNextFrame      = FALSE;
		m_bUncoveredPauseNextFrame   = FALSE;
		m_bNoUncoveredPauseNextFrame = FALSE;
	}

	HostNetTick();
	NetGhostsTick();
	NetGraffitiTick();
	readInput();
#ifdef PORT_DEV
	DevMenuTick();
#endif
	TickRateInputRead();
	// above the frame rate the GPU keeps up with, ticks are run without drawing them, so the game keeps its speed
	// DrawSkip (the mission hides the frame it moves the players and the camera in) hides a 60 Hz frame: all its ticks
	static BOOL s_hidden;
	BOOL skip = HostSkipDraw() ? TRUE : FALSE;
	if (g_tick60) s_hidden = FALSE;
	g_drawFollows = !skip || g_tickRate > 60;   // (above 60 Hz one tick of each 60 Hz frame is drawn: HostSkipDraw)
	this->m_bSkipDraw = FALSE;
	this->ActionExec();
	if (this->m_bSkipDraw) s_hidden = TRUE;
	this->m_bSkipDraw = skip || s_hidden;
	TickRateDraw(!this->m_bSkipDraw && this->m_DrawMode == eDRAWMODE_YES);
	TickRateInputFrameEnd();

	if (this->m_DrawMode == eDRAWMODE_YES) {
		rdtsc();

		// The colours are set up in the graphics settings (0-255 per channel)
		this->m_Color        = ((GS(COLOR_R) << 8 | GS(COLOR_G)) << 8) | GS(COLOR_B);
		this->m_AmbientColor = ((GS(AMBIENT_R) << 8 | GS(AMBIENT_G)) << 8) | GS(AMBIENT_B);
		this->m_ShadowColor  = (((GS(SHADOWCOLOR_A) << 8 | GS(SHADOWCOLOR_R)) << 8 | GS(SHADOWCOLOR_G)) << 8) | GS(SHADOWCOLOR_B);
		if (!this->m_bUseFallbackBgColor) {
			this->m_BgColor = ((GS(BGCOLOR_R) << 8 | GS(BGCOLOR_G)) << 8) | GS(BGCOLOR_B);
		} else {
			this->m_BgColor = this->m_BgColorFallback;
		}

		CLightingAction * lighting = (CLightingAction *)this->m_lpActTbl[eACTID_MISSIONMANAGERCHILD_0xE7];
		if (lighting) {
			lighting->setAmbientColour(this->m_AmbientColor);
			lighting->setColour(this->m_Color);
		}

		g_graphicsCOMChild->setGammaRampChannel(GSF(G_CONTRAST_R), GSF(G_LUMINANCE_R), CHANNEL_R);
		g_graphicsCOMChild->setGammaRampChannel(GSF(G_CONTRAST_G), GSF(G_LUMINANCE_G), CHANNEL_G);
		g_graphicsCOMChild->setGammaRampChannel(GSF(G_CONTRAST_B), GSF(G_LUMINANCE_B), CHANNEL_B);
		g_graphicsCOMChild->commitGammaRamp();

		g_pMGameGLInterface->setMipMapLODBias(0, GSF(MIPMAPLOD_BIAS));
		g_pMGameGLInterface->setMipMapLODBias(1, GSF(MIPMAPLOD_BIAS));

		this->draw();

		if (this->m_bDrawProfilingInfo) {
			if (g_texIndex != -1) {
				g_texIndex = -1;
				g_pMGameGLInterface->setRenderTargetFromArray(-1);
			}
			if (g_pMGameGLInterface->return0() >= 0) {
				if (g_textureOps[0] != 1) {
					g_textureOps[0] = 1;
					g_pMGameGLInterface->setTextureOps(0, 1);
				}
				if (g_texIndexPerStage[0] != -1) {
					g_texIndexPerStage[0] = -1;
					g_pMGameGLInterface->setTextureByIndex(0, -1);
				}
				if (g_texIndexPerStage[1] != -1) {
					g_texIndexPerStage[1] = -1;
					g_pMGameGLInterface->setTextureByIndex(1, -1);
				}
				g_lpTimesNewRoman->drawFormat(0x32, 300,   "Object=%d", g_objectCount);
				g_objectCount = 0;
				g_lpTimesNewRoman->drawFormat(0x32, 0x140, "Fps=%d", this->m_PerfCounters.fps);
				g_lpTimesNewRoman->drawFormat(0x32, 0x154, "Tps=%d", this->m_PerfCounters.trianglesPerSecond);
				g_lpTimesNewRoman->drawFormat(0x32, 0x168, "Tpf=%d", this->m_PerfCounters.frameTriangleCnt);
				g_lpTimesNewRoman->drawFormat(0x32, 0x17C, "Exec =%dus", this->m_ExecPerfCount.QuadPart);
				g_lpTimesNewRoman->drawFormat(0x32, 400,   "Draw =%dus", this->m_DrawPerfCount.QuadPart);
				if (g_textureOps[0] != 2) {
					g_textureOps[0] = 2;
					g_pMGameGLInterface->setTextureOps(0, 2);
				}
				DrawDebugExtras_MAYBE();
				g_pMGameGLInterface->ReturnZeroAlt();
			}
		}
		if (!this->m_bSkipDraw) g_pMGameGLInterface->swapDefault();
	} else if (this->m_DrawMode == eDRAWMODE_WAITVBLANK) {
		while (getVblankCount() == this->m_dwFrameCount_MAYBE) {}
		this->m_DrawMode = eDRAWMODE_YES;
		if (!this->m_bSkipDraw) g_pMGameGLInterface->swapDefault();
	}

	if (g_tick60) {
		this->m_dwAnimCount_MAYBE++;
		this->m_dwAnimStep_MAYBE++;
	}
}

// Address: 0x00013F80
// Status: matching
int CActMan::Idle() {
	if (this->m_InitState >= 0) while (true) {
		if (!this->m_bFatal) this->IdleSub();
		else {
			readInput();
			Sleep(0x10);
		}
	} else return -1;
}

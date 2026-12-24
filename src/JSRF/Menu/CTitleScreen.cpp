/* JSRF Decompilation: JSRF/Menu/CTitleScreen.cpp
Object 0x0007D5D0-0x0007E00F: the title screen action
CTitleScreen. The draw-tree action CTitleScreenHost that makes it is the next
object (CTitleScreenHost.cpp).

Order. The state methods are defined in the order of the two tables. What
uses nothing defined behind it comes out first; the rest waited and follows in
source order behind the scalar deleting destructor (which waits for the
destructor): the draw function (it calls SetView, defined at the end), the
four exec states that call UpdateControllerConnections, the draw state made of two smaller
ones (inline, the second defined behind it) and the one that calls
DrawMenuItems.
*/

#include "../Hud/CTextBox.hpp"
#include "CTitleScreen.hpp"
#include "../Sound/CTrtADXStreamManagerXbox.hpp"
#include "../Event/CFadeManager.hpp"
#include "../Mission/CProgress.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../Files/CXboxSaveManager.hpp"
#include "../Files/Files.hpp"
#include "../Input/PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Hud/CTextRenderer.hpp"
#include "../../MUSASHI/CMGameGL.hpp"
#include "../../MUSASHI/CQuadBatch.hpp"
#include "../Hud/ScreenVertex.hpp"

extern BOOL g_fogEnable;
extern UINT g_activeController_MAYBE;
int getSomeUnknownAllocated_0x6Field();
void setMusic(int id, UINT mode);
void setGarageMusic(int id);   // port: the garage's music, which the custom music may take (Sound/CTrtADXStreamManagerXbox.cpp)
void OpenTitleSettingsShortcut();
void DrawTitleSettingsOverlay();
// port: the pause screen's settings (Menu/PauseSettings.cpp), on Y here too: the same menu in both places
BOOL PauseSettingsOpen();
#ifdef PORT_DEV
// port: the test builds' menu (Menu/DevMenu.cpp)
BOOL DevMenuGoing();
void DevMenuHint();
#endif
void PauseSettingsShow();
BOOL PauseSettingsInput();
void PauseSettingsOverlay();
// port: Online, the fourth entry (Menu/NetLobby.cpp)
extern CQuadBatch * g_quadBatch;
extern int g_texIndexPerStage[4];
extern "C" int HostTitleOnlineDrawn(void);   // host/textures.cpp
float TextStringWidth(float scaleFactor, char * text);
BOOL NetLobbyAvailable();
BOOL NetLobbyOpen();
void NetLobbyShow();
BOOL NetLobbyInput();
BOOL NetLobbyWaiting();
int NetLobbyStart();
extern "C" int HostTitleSkipPress(void);
extern "C" int HostTitleChoice(void);
void NetLobbyOverlay();

// Exec and draw methods of CTitleScreen by state (the tables are in .data in
// front of the vectors below; entry 8 is a method with no code, folded into
// 0x00011C90, and entry 9 is not set)
static void (CTitleScreen::*g_titleStateExecs[])() = {
	&CTitleScreen::WaitOneSecond,
	&CTitleScreen::PlayAnimationForward,
	&CTitleScreen::WaitForPress,
	&CTitleScreen::PulsePressStart,
	&CTitleScreen::RunTitleMenu,
	&CTitleScreen::PlayAnimationBackward,
	&CTitleScreen::PulseUntilPress,
	&CTitleScreen::DeleteDemoWhenReady,
	&CTitleScreen::nop,
	NULL
};

static void (CTitleScreen::*g_titleStateDraws[])() = {
	&CTitleScreen::nop,
	&CTitleScreen::DrawAnimationFrame,
	&CTitleScreen::DrawAnimationFrame,
	&CTitleScreen::DrawPressStartScreen,
	&CTitleScreen::DrawMenuScreen,
	&CTitleScreen::DrawAnimationFrame,
	&CTitleScreen::DrawLogoParts,
	&CTitleScreen::DrawAnimationAtStart,
	&CTitleScreen::nop,
	NULL,
	&CTitleScreen::DrawPressStart,
	&CTitleScreen::DrawMenuItems
};

// The two ends of the line handed to LookAt, then a value for the graphics
// interface (-5.0) and twelve bytes that no code in this object reads
static D3DVECTOR g_titleEye = { 32.0f, -24.0f, -3900.0f };
static D3DVECTOR g_titleTarget = { 32.0f, -24.0f, 0.0f };
static float g_titleDepthBias[4] = { -5.0f, 0.0f, 0.0f, -50.0f };

// Address: 0x0007D5D0
// Status: matching
CTitleScreen::CTitleScreen(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	this->state = 0;
	this->frameCount = 0;
	this->stateFrames = 0;
	this->pressSeen_MAYBE = 0;
	this->menuCursor = 0;
	this->fadeAmount_MAYBE = 0;
	this->animFrame = 0;
	this->lastDirection = 0;
	this->directionFrames = 0;
	this->menuFrames = 0;
	this->chosen = 0;
	this->padConnected = 0;
	this->saveExists = g_XboxSaveManager.SaveDataExists(NULL);
	TitleFile * file = (TitleFile *)FileGet(eFILETYPE_TITLE, 0, 0, 0);
	this->titleSprites = file->sprites;
	this->animation = file->animation;
	g_lpProgress->Hide();
}

// Address: 0x0007D680
// Status: matching
CTitleScreen::~CTitleScreen() {
	if (this->chosen == 0) {
		FadeOutMusic(0);
	}
}

// Address: 0x0007D6E0
// Status: matching
void CTitleScreen::Exec0Default() {
	// port: a player who joined a game is at the menu, which waits for the host (RunTitleMenu), not at PRESS START
	if (NetLobbyWaiting() && (this->state == 2 || this->state == 3 || this->state == 5 || this->state == 6)) {
		this->state = 4;
		this->stateFrames = 0;
		this->pressSeen_MAYBE = 1;
		this->animFrame = (float)(*this->animation)->frames - 1.0f;
	}
	// port: a test begins at the menu (JSRF_START=menu or load, host/start.cpp), as if start had been pressed
#ifdef PORT_DEV
	if (this->state < 4 && (DevMenuGoing() || HostTitleSkipPress())) {
#else
	if (this->state < 4 && HostTitleSkipPress()) {
#endif
		this->state = 4;
		this->stateFrames = 0;
		this->pressSeen_MAYBE = 1;
		this->fadeStep = 1.0f / 60.0f;
		this->titleSprites->sprites[2]->alphaOverride = 0;
		this->animFrame = (float)(*this->animation)->frames - 1.0f;
	}
	// port: what a test's script steps on (host/script.cpp)
	// (its animation and what follows it, which start ends, and PRESS START)
	if (this->state == 1 || this->state == 2 || this->state == 5 || this->state == 6) HostScreen("title:intro");
	if (this->state == 3) HostScreen("title:press");
	if (this->state == 4 && !PauseSettingsOpen() && !NetLobbyOpen()) HostScreen("title:menu cursor=%d saves=%d", this->menuCursor, this->saveExists);
	(this->*g_titleStateExecs[this->state])();
	this->frameCount++;
}

// Address: 0x0007DA30
// Status: matching
void CTitleScreen::DrawListDefault(unsigned) {
	BOOL fog = g_fogEnable;
	if (g_fogEnable) {
		g_fogEnable = FALSE;
		g_pMGameGLInterface->setFogEnable(FALSE);
	}
	this->SetView();
	(this->*g_titleStateDraws[this->state])();
	g_pMGameGLInterface->SetDepthBias(0);
	if (g_fogEnable != fog) {
		g_fogEnable = fog;
		g_pMGameGLInterface->setFogEnable(fog);
	}
}

// Address: 0x0007D700
// Status: matching
void CTitleScreen::WaitOneSecond() {
	if (this->stateFrames++ >= 60) {
		this->state = 1;
		this->stateFrames = 0;
		this->animFrame = 0;
		this->fadeStep = 1.0f / 60.0f;
		this->titleSprites->sprites[2]->alphaOverride = 0;
	}
}

// Address: 0x0007D730
// Status: matching
void CTitleScreen::PlayAnimationForward() {
	float frame = this->animFrame + 1.0f;
	this->animFrame = frame;
	if (!(g_inputs[0].pressedButtonMask & 5) && !(g_inputs[1].pressedButtonMask & 5) &&
		!(g_inputs[2].pressedButtonMask & 5) && !(g_inputs[3].pressedButtonMask & 5)) {
		float last = (float)(*this->animation)->frames - 1.0f;
		if (last <= frame) {
			this->state = 2;
			this->stateFrames = 0;
			this->animFrame = (float)(*this->animation)->frames - 1.0f;
		}
	} else {
		this->state = 3;
		this->stateFrames = 0;
		this->animFrame = (float)(*this->animation)->frames - 1.0f;
	}
}

// Address: 0x0007D7F0
// Status: matching
void CTitleScreen::WaitForPress() {
	if (!(g_inputs[0].pressedButtonMask & 1) && !(g_inputs[1].pressedButtonMask & 1) &&
		!(g_inputs[2].pressedButtonMask & 1) && !(g_inputs[3].pressedButtonMask & 1)) {
		if (this->stateFrames++ >= 180) {
			this->stateFrames = 0;
			this->state = 3;
			this->pressSeen_MAYBE = 0;
		}
	} else {
		this->stateFrames = 0;
		this->state = 3;
		this->pressSeen_MAYBE = 1;
	}
}

// Address: 0x0007DAE0
// Status: matching
void CTitleScreen::PulsePressStart() {
	if (!(g_inputs[0].pressedButtonMask & 1) && !(g_inputs[1].pressedButtonMask & 1) &&
		!(g_inputs[2].pressedButtonMask & 1) && !(g_inputs[3].pressedButtonMask & 1)) {
		if (this->stateFrames++ >= 420) {
			this->state = 5;
			this->UpdateControllerConnections();
			this->stateFrames = 0;
			this->pressSeen_MAYBE = 1;
			this->animFrame = (float)(*this->animation)->frames - 1.0f;
		}
	} else {
		this->state = 4;
		this->stateFrames = 0;
		this->pressSeen_MAYBE = 1;
		playSound(eSFXFILE_SYS, 0, NULL);
	}
	this->titleSprites->sprites[2]->alphaOverride = this->fadeStep + this->titleSprites->sprites[2]->alphaOverride;
	if (this->titleSprites->sprites[2]->alphaOverride > 1.0f) {
		this->titleSprites->sprites[2]->alphaOverride = 1.0f;
		this->fadeStep = -1.0f / 60.0f;
	}
	if (this->titleSprites->sprites[2]->alphaOverride < 0.0f) {
		this->titleSprites->sprites[2]->alphaOverride = 0;
		this->fadeStep = 1.0f / 60.0f;
	}
}

// Address: 0x0007DBD0
// Status: matching
// Up (a held 0x1000 or a stick pushed up) wins over down (0x2000 or the stick down); with neither, a press of A or
// Start chooses the item, and 600 idle frames run the animation backward (state 5). The stick searches set flags,
// tested behind them (the compiler threads them into jumps).
void CTitleScreen::RunTitleMenu() {
	this->menuFrames++;
	if (g_lpActMan->GetAction(eACTID_ROBOYMENUFULL) != NULL) return;
	UINT confirmMask = 5;   // A or start, as for the other entries
	// port: Y (or back) opens the settings, the pause screen's; while they are open they take the pad, and the title
	// waits (it would go back to its demo after ten seconds)
	if (PauseSettingsInput()) {
		this->stateFrames = 0;
		this->lastDirection = 0;
		return;
	}
	// port: Online begins its game, as New Game chosen here does (host/start.cpp makes it the online game): when its
	// host chooses Start, or for a player who joined
	// (or a test chooses Load Game: JSRF_START=load, host/start.cpp)
	int begin = NetLobbyStart();
	if (begin < 0) begin = HostTitleChoice();
#ifdef PORT_DEV
	if (begin < 0 && DevMenuGoing()) begin = 0;   // (New Game, which host/start.cpp makes what was chosen there)
#endif
	if (begin >= 0) {
		this->menuCursor = begin;
		this->state = 7;
		g_lpActMan->SetGlobal(eGLOBAL_NEXTSEQUENCEMETHOD, 14);
		g_lpActMan->SetGlobal(eGLOBAL_TITLEMENUSELECTION, begin);
		this->lastDirection = 0;
		SetFadeEndColour(0xFF000000, 1.0f / 60.0f);
		playSound(eSFXFILE_SYS, 0, NULL);
		this->chosen = 1;
		setGarageMusic(0x1E);   // port: the garage's default song, as the custom music has it
		return;
	}
	if (NetLobbyInput() || NetLobbyWaiting()) {
		this->stateFrames = 0;
		this->lastDirection = 0;
		// waiting for the host: nothing else to choose here (and only then: B has just closed it otherwise)
		if (!NetLobbyOpen() && NetLobbyWaiting()) NetLobbyShow();
		return;
	}
	for (UINT i = 0; i < 4; i++) {
		if (g_inputs[i].pressedButtonMask & (0x40 | 0x200)) {
			g_activeController_MAYBE = i;
			PauseSettingsShow();
			this->stateFrames = 0;
			this->lastDirection = 0;
			return;
		}
	}
	// Keep Settings selectable while the player reads or changes items.
	if (this->menuCursor == 3) this->stateFrames = 0;
	BOOL up = FALSE;
	BOOL down = FALSE;
	// The original title selector only moved from the left stick. Accept the
	// d-pad here too so the added fourth entry is reachable with a controller.
	for (UINT i = 0; i < 4; i++) {
		if (g_inputs[i].pressedButtonMask & 0x1000) {
			up = TRUE;
			break;
		}
		if (g_inputs[i].pressedButtonMask & 0x2000) {
			down = TRUE;
			break;
		}
	}
	if (up || down) {
		// port: a d-pad press has chosen the direction
	} else if ((g_inputs[0].heldButtonMask & 0x1000) || (g_inputs[1].heldButtonMask & 0x1000) ||
		(g_inputs[2].heldButtonMask & 0x1000) || (g_inputs[3].heldButtonMask & 0x1000)) {
		up = TRUE;
	} else {
		for (UINT i = 0; i < 4; i++) {
			if (g_inputs[i].lStickY <= -0.5f) {
				up = TRUE;
				break;
			}
		}
	}
	if (!up && !down) {
		if ((g_inputs[0].heldButtonMask & 0x2000) || (g_inputs[1].heldButtonMask & 0x2000) ||
			(g_inputs[2].heldButtonMask & 0x2000) || (g_inputs[3].heldButtonMask & 0x2000)) {
			down = TRUE;
		} else {
			for (UINT i = 0; i < 4; i++) {
				if (g_inputs[i].lStickY >= 0.5f) {
					down = TRUE;
					break;
				}
			}
		}
	}
	if (!up && !down) {
		if ((g_inputs[0].pressedButtonMask & confirmMask) || (g_inputs[1].pressedButtonMask & confirmMask) ||
			(g_inputs[2].pressedButtonMask & confirmMask) || (g_inputs[3].pressedButtonMask & confirmMask)) {
			for (UINT i = 0; i < 4; i++) {
				if (g_inputs[i].pressedButtonMask & confirmMask) {
					g_activeController_MAYBE = i;
					break;
				}
			}
			if (this->menuCursor == 3) {
				NetLobbyShow();
				this->lastDirection = 0;
				return;
			}
			this->state = 7;
			g_lpActMan->SetGlobal(eGLOBAL_NEXTSEQUENCEMETHOD, 14);
			g_lpActMan->SetGlobal(eGLOBAL_TITLEMENUSELECTION, this->menuCursor);
			this->lastDirection = 0;
			SetFadeEndColour(0xFF000000, 1.0f / 60.0f);
			playSound(eSFXFILE_SYS, 0, NULL);
			this->chosen = 1;
			setGarageMusic(0x1E);   // port: (as above)
		} else {
			if (this->menuCursor != 3 && this->stateFrames++ >= 600) {
				this->state = 5;
				this->UpdateControllerConnections();
				this->stateFrames = 0;
				this->animFrame = (float)(*this->animation)->frames - 1.0f;
			}
			this->lastDirection = 0;
		}
		return;
	}
	if (down) {
		if (this->lastDirection != 2 || ++this->directionFrames > 10) {
			this->menuCursor++;
			if (this->menuCursor >= (NetLobbyAvailable() ? 4 : 3)) {
				this->menuCursor = 0;
			}
			if (this->saveExists == 0 && this->menuCursor == 1) {
				this->menuCursor = 2;
			}
			this->stateFrames = 0;
			this->lastDirection = 2;
			this->directionFrames = 0;
			playSound(eSFXFILE_SYS, 3, NULL);
		}
	} else {
		if (this->lastDirection != 1 || ++this->directionFrames > 10) {
			this->menuCursor--;
			if (this->menuCursor < 0) {
				this->menuCursor = NetLobbyAvailable() ? 3 : 2;
			}
			if (this->saveExists == 0 && this->menuCursor == 1) {
				this->menuCursor = 0;
			}
			this->stateFrames = 0;
			this->lastDirection = 1;
			this->directionFrames = 0;
			playSound(eSFXFILE_SYS, 3, NULL);
		}
	}
}

// Address: 0x0007DE20
// Status: matching
void CTitleScreen::PlayAnimationBackward() {
	this->animFrame -= 1.0f;
	if (!(g_inputs[0].pressedButtonMask & 0xFFF) && !(g_inputs[1].pressedButtonMask & 0xFFF) &&
		!(g_inputs[2].pressedButtonMask & 0xFFF) && !(g_inputs[3].pressedButtonMask & 0xFFF) &&
		!this->UpdateControllerConnections()) {
		if (this->animFrame <= 0.0f) {
			this->state = 6;
			this->stateFrames = 0;
			this->animFrame = 0;
			this->titleSprites->sprites[1]->alphaOverride = 0;
			this->fadeStep = 1.0f / 60.0f;
		}
	} else {
		this->state = 3;
		this->stateFrames = 0;
		this->animFrame = (float)(*this->animation)->frames - 1.0f;
		this->titleSprites->sprites[2]->alphaOverride = 0;
	}
}

// Address: 0x0007DED0
// Status: matching
void CTitleScreen::PulseUntilPress() {
	if ((g_inputs[0].pressedButtonMask & 0xFFF) || (g_inputs[1].pressedButtonMask & 0xFFF) ||
		(g_inputs[2].pressedButtonMask & 0xFFF) || (g_inputs[3].pressedButtonMask & 0xFFF) ||
		this->UpdateControllerConnections()) {
		this->state = 3;
		this->titleSprites->sprites[2]->alphaOverride = 0;
		this->stateFrames = 0;
		this->animFrame = (float)(*this->animation)->frames - 1.0f;
	}
	this->titleSprites->sprites[1]->alphaOverride = this->fadeStep + this->titleSprites->sprites[1]->alphaOverride;
	if (this->titleSprites->sprites[1]->alphaOverride > 1.0f) {
		this->titleSprites->sprites[1]->alphaOverride = 1.0f;
		this->fadeStep = -1.0f / 60.0f;
	}
	if (this->titleSprites->sprites[1]->alphaOverride < 0.0f) {
		this->titleSprites->sprites[1]->alphaOverride = 0;
		this->fadeStep = 1.0f / 60.0f;
	}
}

// Address: 0x0007D850
// Status: matching
void CTitleScreen::DeleteDemoWhenReady() {
	if (getSomeUnknownAllocated_0x6Field()) {
		CActBase * demo = g_lpActMan->GetAction(eACTID_DEMOINITIALIZER);
		if (demo != NULL) {
			demo->SetDelete(demo);
			demo->SetDeleteChild(demo->m_lpChild);
		}
		this->state = 9;
	}
}

// Address: 0x0007D890
// Status: matching
inline void CTitleScreen::DrawAnimationFrame() {
	this->titleSprites->sprites[3]->Draw(*this->animation, this->animFrame);
}

// Address: 0x0007DFA0
// Status: matching
void CTitleScreen::DrawPressStartScreen() {
	this->DrawAnimationFrame();
	this->DrawPressStart();
}

// Address: 0x0007DFD0
// Status: matching
void CTitleScreen::DrawMenuScreen() {
	if (g_lpActMan->GetAction(eACTID_ROBOYMENUFULL) != NULL) {
		DrawTitleSettingsOverlay();
		return;
	}
	// port: the settings in place of the logo and the menu while open; the menu draws the "Y  Settings" hint otherwise
	if (PauseSettingsOpen()) {
		PauseSettingsOverlay();
		return;
	}
	if (NetLobbyOpen()) {
		NetLobbyOverlay();
		return;
	}
	this->titleSprites->sprites[3]->Draw(*this->animation, (float)(*this->animation)->frames - 1.0f);
	this->DrawMenuItems();
	void DrawPortVersion();   // port: Menu/PauseSettings.cpp
	DrawPortVersion();
#ifdef PORT_DEV
	DevMenuHint();
#endif
}

// Address: 0x0007D8B0
// Status: matching
void CTitleScreen::DrawLogoParts() {
	this->titleSprites->sprites[0]->Draw(NULL, 0);
	this->titleSprites->sprites[1]->Draw(NULL, 0);
}

// Address: 0x0007D8E0
// Status: matching
void CTitleScreen::DrawAnimationAtStart() {
	this->titleSprites->sprites[3]->Draw(NULL, 0);
}

// Address: 0x0007D8F0
// Status: matching
inline void CTitleScreen::DrawPressStart() {
	this->titleSprites->sprites[2]->Draw(NULL, 0);
}

// Address: 0x0007D900
// Status: matching
void CTitleScreen::DrawMenuItems() {
	for (int i = 0; i < 3; i++) {
		if (i != this->menuCursor) {
			this->titleSprites->sprites[4 + i]->SetPartColour(0xFF646464);
		} else {
			this->titleSprites->sprites[4 + i]->SetPartColour(0xFFFFA000);
		}
	}
	this->titleSprites->sprites[4]->Draw(NULL, 0);
	this->titleSprites->sprites[5]->Draw(NULL, 0);
	this->titleSprites->sprites[6]->Draw(NULL, 0);
	// port: the fourth entry, Online (Menu/NetLobby.cpp), an entry as the three above it are: the fourth place of their
	// sheet (rows 160 to 200 of its 256, a panel Sega left empty; the hd folder's sheet has ONLINE lettered in it,
	// tools/hdtitle.py), a place below the third's (each is 25.6 by 4 of the title's units, 10.667 pixels a unit about
	// the middle of the picture), in the colour of the chosen entry or of the others. Where the sheet has no letters
	// (no hd folder, or one of before the entry), the game's text names it on the panel.
	if (NetLobbyAvailable()) {
		D3DCOLOR colour = this->menuCursor == 3 ? 0xFFFFA000 : 0xFF646464;
		Progress * third = this->titleSprites->sprites[6];
		int sheet = -1;
		for (UINT i = 0; i < third->matrixCount && sheet < 0; i++)
			if (third->meshes[i].partCount) sheet = third->GetPartTexture(third->meshes[i].parts[0].partTextureIndex);
		if (sheet >= 0) {
			const float left = 320.0f - 12.8f * 32.0f / 3.0f, right = 320.0f + 12.8f * 32.0f / 3.0f;
			const float top = 240.0f + 10.0f * 32.0f / 3.0f, bottom = 240.0f + 14.0f * 32.0f / 3.0f;
			ScreenVertex panel[4] = {
				{ left, top, colour, 0, 0.0f, 0.625f },
				{ right, top, colour, 0, 1.0f, 0.625f },
				{ left, bottom, colour, 0, 0.0f, 0.78125f },
				{ right, bottom, colour, 0, 1.0f, 0.78125f },
			};
			if (g_texIndexPerStage[0] != sheet) {
				g_texIndexPerStage[0] = sheet;
				g_pMGameGLInterface->setTextureByIndex(0, sheet);
			}
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}
			g_quadBatch->SetScale(1.51f, 0);
			g_quadBatch->DrawQuad(panel, 0);
			g_quadBatch->SetScale(5.0f, 0);
		}
		if (sheet < 0 || !HostTitleOnlineDrawn()) {
			static char entry[] = "ONLINE";
			drawText(320.0f - TextStringWidth(1.15f, entry) * 0.5f, 353.0f, 1.05f, colour, 1.15f, 1.15f, entry);
		}
	}
	// port: Y opens the settings (RoboyMenuInput.cpp), as the hint in the bottom left corner says, as on the pause screen
	PauseSettingsOverlay();   // the hint, while the settings are closed
}

// Address: 0x0007D970
// Status: matching
BOOL CTitleScreen::UpdateControllerConnections() {
	BOOL changed = FALSE;
	for (int i = 0; i < 4; i++) {
		UINT bit = 1 << i;
		if (g_inputs[i].connected) {
			if (!(this->padConnected & bit)) {
				changed = TRUE;
			}
			this->padConnected |= bit;
		} else {
			this->padConnected &= ~bit;
		}
	}
	return changed;
}

// The view of the title screen.
inline void CTitleScreen::SetView() {
	g_pMGameGLInterface->SetDepthBias(g_titleDepthBias[0]);
	g_pMGameGLInterface->SetProjection(0xB6, 1.0f, 4000.0f);
	LookAt((float *)&g_titleEye, (float *)&g_titleTarget, 0);
}

// Address: 0x0007DA10
// Status: matching
// CTitleScreen::`scalar_deleting_destructor', generated here with the vtable
// by the constructor 0x0007D5D0.

// Eliminated by link time code generation (aliased with 0x00011C90)
void CTitleScreen::nop() {
}

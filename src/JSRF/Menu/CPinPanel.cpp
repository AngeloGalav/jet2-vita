/* JSRF Decompilation: JSRF/Menu/CPinPanel.cpp
CPinPanel, 0x00113700-0x00113C20.
*/

#include <string.h>
#include "../Mission/MissionMap.hpp"
#include "../Files/Files.hpp"

void NetGhostCityCounts();   // port: Player/NetGhost.cpp
BOOL PauseSettingsOpen();    // port: Menu/PauseSettings.cpp

// port: online, a stage's piece of the map is tinted with the colour of the gang that has the most of the stage's
// graffiti (of its marks, as the HUD counts them: host/online.cpp's HostNetGangShare). 0: nobody has any there, or it
// has none to be had (the Garage), and the piece is as the disc has it
extern "C" int HostNetState(void);
extern "C" int HostNetGangShare(int stage, float share[4]);
extern "C" unsigned HostGangColour(int gang);
int NetGraffitiKey(UINT stageID, UINT tagIndex);   // Graffiti/NetGraffiti.cpp
extern int g_iStageIndexToId[24];
extern BOOL g_fogEnable;
// The colour is laid over the piece as a fog is: a linear one from so far before the eye to so far past the map that
// every point of the map has the same of it, PIECE_FOG of the gang's colour to the rest of the piece's own
static const float PIECE_FOG = 0.75f, PIECE_FOG_END = 100000.0f * (1.0f - PIECE_FOG), PIECE_FOG_START = -100000.0f * PIECE_FOG;

static DWORD PieceColour(UINT piece) {
    if (HostNetState() != 3) return 0;
    int key = NetGraffitiKey((UINT)g_iStageIndexToId[piece], 0);
    float share[4];
    if (key < 0 || !HostNetGangShare(key / 80, share)) return 0;
    int most = 0;
    for (int gang = 1; gang < 4; gang++)
        if (share[gang] > share[most]) most = gang;   // (share[0] is 0: a stage two gangs have as much of is the first's)
    return most ? HostGangColour(most) : 0;
}

// Address: 0x00113A30
// Status: matching
// Loads the panel and mark sprites that the owner flagged. Both loops are indexed: written
// as pointer walks, VC7 merges the flag pointer with the mark pointer.
CPinPanel::CPinPanel(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) : CDrawBase(lpParent, ActID, ActFlag) {
    CPauseScreen * owner = (CPauseScreen *)g_lpActMan->GetAction(eACTID_PAUSESCREEN);
    if (owner == NULL) {
        this->SetDelete(this);
        this->SetDeleteChild(this->m_lpChild);
    } else {
        for (int i = 0; i < 23; i++) {
            this->panels[i] = NULL;
            this->marks[i] = NULL;
        }
        this->eye.x = g_pinPanelEye.x;
        this->eye.y = g_pinPanelEye.y;
        this->eye.z = g_pinPanelEye.z;
        this->target.x = g_pinPanelTarget.x;
        this->target.y = g_pinPanelTarget.y;
        this->target.z = g_pinPanelTarget.z;
        this->angles[0] = (int)(g_pinPanelAngles.x * (65536.0f / 360.0f));
        this->angles[1] = (int)(g_pinPanelAngles.y * (65536.0f / 360.0f));
        this->angles[2] = (int)(g_pinPanelAngles.z * (65536.0f / 360.0f));
        this->spare1_MAYBE = 0;
        this->spare2_MAYBE = 0;
        this->progress = 0.0f;
        this->offset.x = -32.0f;
        this->offset.y = 24.0f;
        this->offset.z = 42.0f;
        this->speed = 1.0f;
        for (int i = 0; i < 23; i++) {
            if (owner->specialEnabled[i] == 1) {
                this->panels[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, i + 0xA7);
                if (this->panels[i] != NULL) {
                    this->panels[i]->flags &= ~1;
                    this->panels[i]->flags |= 1;
                }
                this->marks[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, i + 0xBE);
                if (this->marks[i] != NULL) {
                    this->marks[i]->flags &= ~1;
                    this->marks[i]->flags |= 1;
                }
            }
        }
        this->m_dwZSort = 0x15;
    }
}

// Address: 0x00113700
// Status: matching
CPinPanel::~CPinPanel() {
}

// Address: 0x00113710
// Status: matching
// Runs the fade (0 to 1.5 and back) and closes itself when the 0x1167 object is gone.
void CPinPanel::Exec0CoveredPause() {
    if (g_lpActMan->GetAction(eACTID_PAUSESCREEN) == NULL && this != NULL) {
        this->SetDelete(this);
        this->SetDeleteChild(this->m_lpChild);
    }
    this->progress = this->speed * (1.0f / 30.0f) + this->progress;
    if (this->speed > 0.0f) {
        if (this->progress >= 1.5f) {
            this->progress = 1.5f;
            this->speed = -1.0f;
        }
    } else if (this->progress <= 0.0f) {
        this->progress = 0.0f;
        this->speed = 1.0f;
    }
}

// Address: 0x001137B0
// Status: matching
// Draws the panels of the pins that the owner flagged, each with its mark projected on top.
void CPinPanel::DrawListCoveredPause(unsigned pass) {
    if (PauseSettingsOpen()) return;   // port: the settings take the screen
    float origin[3];
    float screen[2];
    D3DVECTOR projected;
    D3DRECT rect;
    origin[0] = 0.0f;
    origin[1] = 0.0f;
    origin[2] = 0.0f;
    float a = this->progress;
    if (a > 1.0f) a = 1.0f;
    rint(a * 255.0f);
    rect.x1 = 0;
    rect.y1 = 0;
    rect.x2 = 640;
    rect.y2 = 480;
    g_pMGameGLInterface->SetDepthBias(0.0f);
    g_pMGameGLInterface->setViewport(&rect);
    g_pMGameGLInterface->SetProjection(0x3555, 1.0f, 4000.0f);
    g_lpActMan->DrawChildren();
    if (g_lpActMan->GetAction(eACTID_PAUSESCREEN) != NULL) {
        switch (pass) {
        case 0:
        case 8:
        case 0x13: {
            PushIdentityMatrix();
            SetTranslateTransformedCoord(&this->eye.x);
            RotateCoord(this->angles, 0);
            LookAt(&this->target.x, origin, 0);
            LightSettings light = *g_lightStack.ptrIntoArray1;
            light.lightDirection1.x = 0.0f;
            light.lightDirection1.y = 0.0f;
            light.lightDirection1.z = 1.0f;
            light.fogEnable = FALSE;
            light.lightColour = 0xFFFFFF;
            light.ambient = 0xFFFFFF;
            g_lightStack.PushPart();
            g_lightStack.SetPart(&light);
            g_lightStack.ApplyPartLights(FALSE);
            // port: the fog as it is (its enable, mode, start, end and density, which are next to each other, and its colour)
            DWORD fog[6];
            memcpy(fog, &D3D__RenderState[D3DRS_FOGENABLE], 5 * sizeof(DWORD));
            fog[5] = D3D__RenderState[D3DRS_FOGCOLOR];
            for (UINT i = 0; i < 23; i++) {
                if (this->panels[i] != NULL) {
                    DWORD colour = PieceColour(i);
                    if (colour) {
                        g_pMGameGLInterface->SetFogColour(colour);
                        g_pMGameGLInterface->SetFogTable(*(DWORD *)&PIECE_FOG_START, *(DWORD *)&PIECE_FOG_END, 1.0f);
                        g_pMGameGLInterface->setFogEnable(TRUE);
                    }
                    this->panels[i]->Draw(NULL, 0.0f);
                    if (colour) {
                        g_pMGameGLInterface->setFogEnable(g_fogEnable);
                        g_pMGameGLInterface->SetFogColour(fog[5]);
                        memcpy(&D3D__RenderState[D3DRS_FOGTABLEMODE], fog + 1, 4 * sizeof(DWORD));
                    }
                }
                if (this->marks[i] != NULL) {
                    PushMatrix();
                    TransformVertex(&projected.x, (float *)&this->panels[i]->meshes->nodeMatrix);
                    g_pMGameGLInterface->projectHomogeneous(screen, &projected);
                    PopMatrix();
                    PushIdentityMatrix();
                    SetTranslateTransformedCoord(&this->offset.x);
                    TranslateX(screen[0] * 0.1f);
                    TranslateY(screen[1] * -0.1f);
                    this->marks[i]->Draw(NULL, 0.0f);
                    PopMatrix();
                }
            }
            g_lightStack.PopPart();
            PopMatrix();
            NetGhostCityCounts();   // port: online, how many players are in each stage
            g_pMGameGLInterface->SetDepthBias(0.0f);
            break;
        }
        case 7:
            this->m_fZ = 5.0f;
            break;
        }
    }
}

// Address: 0x00113C20
// Status: matching
// Symbol: ??_GCPinPanel@@UAEPAXI@Z
// Compiler-generated scalar deleting destructor.

// Not in the original bytes of this object: the linker folded it into
// CPauseMap::Exec0Default (0x00113CD0) and the vtable points there.
void CPinPanel::Exec0Default() {
    if (g_lpActMan->GetAction(eACTID_PAUSESCREEN) == NULL && this != NULL) {
        this->SetDelete(this);
        this->SetDeleteChild(this->m_lpChild);
    }
}

extern D3DVECTOR g_pinPanelTarget;

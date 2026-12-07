/* JSRF Decompilation: CCountdown, object 0x0010E120-0x0010E8EF.
The constructor uses EH handler 0x00189C88; the following clock constructor
starts a new object at 0x0010E8F0. */
#include "Countdown.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"

extern D3DVECTOR g_defaultPosition_MAYBE;

// Address: 0x0010E120
// Status: matching
// Mode 0 loads all four countdown sprites and blocks the mission timer.
// Modes 1 and 2 load a single word; other modes leave the resource slots untouched.
CCountdown::CCountdown(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, int mode, UINT flags) : CActBase(lpParent, ActID, Flags) {
    this->flags = flags;
    this->mode = mode;
    this->reserved_MAYBE = 0;
    if (mode == 0) g_lpActMan->SetGlobal((eGLOBAL)0x1B4, 1);
    this->position.x = g_defaultPosition_MAYBE.x;
    this->position.y = g_defaultPosition_MAYBE.y;
    this->position.z = g_defaultPosition_MAYBE.z;
    this->state = 0;
    this->counter = 0;
    for (int i = 0; i < 4; i++) {
        this->alpha[i] = 0.0f;
        this->frames_MAYBE[i] = 0;
        this->size[i] = 1.0f;
    }
    this->index = 0;
    switch (this->mode) {
    case 2:
        this->sprites[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x68);
        this->sprites[1] = NULL;
        this->sprites[2] = NULL;
        this->sprites[3] = NULL;
        this->animations[0] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0xF);
        this->animations[1] = NULL;
        this->animations[2] = NULL;
        this->animations[3] = NULL;
        break;
    case 1:
        this->sprites[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x67);
        this->sprites[1] = NULL;
        this->sprites[2] = NULL;
        this->sprites[3] = NULL;
        this->animations[0] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0xE);
        this->animations[1] = NULL;
        this->animations[2] = NULL;
        this->animations[3] = NULL;
        break;
    case 0:
        this->sprites[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x63);
        this->sprites[1] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x64);
        this->sprites[2] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x65);
        this->sprites[3] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x66);
        this->animations[0] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0xA);
        this->animations[1] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0xB);
        this->animations[2] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0xC);
        this->animations[3] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0xD);
        break;
    }
}

// Address: 0x0010E2C0
// Status: matching
CCountdown::~CCountdown() {}

// Address: 0x0010E2D0
// Status: matching
// State 0 falls through to the voice test even when a short mode selects state 2.
// State 1 has its own copy of the showing logic of state 2;
// VC7 merges their common tails. Testing flag bit 31 also keeps its shared zero
// register, unlike a signed comparison of flags with zero.
// The countdown steps on the 60 Hz frames alone (its count of frames must meet 240 while the sprites are still going, or
// the mission's clock is never let go); the ticks between count how far past the frame they are, and the draw shows
// the sprites that part of a step further on.
void CCountdown::Exec0Default() {
    TICK_EVERY(this);
    float * part = TickRest(this, 0);
    if (!g_frame) {
        *part += g_step;
        return;
    }
    *part = 0.0f;
    int i;
    switch ((UINT)this->state) {
    case 0:
        this->counter = 0;
        for (i = 0; i < 4; i++) {
            this->alpha[i] = 0.0f;
            this->frames_MAYBE[i] = 0;
            this->size[i] = 1.0f;
        }
        if (this->mode != 0) this->state = 2;
        else {
            this->state = 1;
            playVoiceLine(1);
        }
    case 1:
        if (GetVoiceLine1State() != 2) break;
        this->state = 2;
        this->counter++;
        switch (this->mode) {
        case 0:
            if (this->counter == 240) g_lpActMan->SetGlobal((eGLOBAL)0x1B4, 0);
            this->alpha[this->index] += (1.0f / 60.0f);
            if (this->alpha[this->index] >= 1.0f) this->alpha[this->index] = 1.0f;
            this->size[this->index] -= (1.0f / 60.0f);
            if (this->size[this->index] <= 0.0f) {
                this->index++;
                if (this->index > 3) {
                    this->index = 3;
                    this->state = 4;
                }
            }
            i = 0;
            if (this->index > 0) do {
                this->alpha[i] -= (1.0f / 30.0f);
                if (this->alpha[i] < 0.0f) this->alpha[i] = 0.0f;
                i++;
            } while (i < this->index);
            break;

        case 1:
        case 2:
            this->alpha[this->index] += (1.0f / 30.0f);
            if (this->alpha[this->index] >= 1.0f) this->alpha[this->index] = 1.0f;
            this->size[this->index] -= (1.0f / 30.0f);
            if (this->size[this->index] <= 0.0f) {
                this->counter = 0;
                this->state = 3;
            }
            break;
        }
        break;
    case 2:
        this->counter++;
        switch (this->mode) {
        case 0:
            if (this->counter == 240) g_lpActMan->SetGlobal((eGLOBAL)0x1B4, 0);
            this->alpha[this->index] += (1.0f / 60.0f);
            if (this->alpha[this->index] >= 1.0f) this->alpha[this->index] = 1.0f;
            this->size[this->index] -= (1.0f / 60.0f);
            if (this->size[this->index] <= 0.0f) {
                this->index++;
                if (this->index > 3) {
                    this->index = 3;
                    this->state = 4;
                }
            }
            i = 0;
            if (this->index > 0) do {
                this->alpha[i] -= (1.0f / 30.0f);
                if (this->alpha[i] < 0.0f) this->alpha[i] = 0.0f;
                i++;
            } while (i < this->index);
            break;

        case 1:
        case 2:
            this->alpha[this->index] += (1.0f / 30.0f);
            if (this->alpha[this->index] >= 1.0f) this->alpha[this->index] = 1.0f;
            this->size[this->index] -= (1.0f / 30.0f);
            if (this->size[this->index] <= 0.0f) {
                this->counter = 0;
                this->state = 3;
            }
            break;
        }
        break;
    case 3:
        this->counter++;
        if (this->counter >= 60) this->state = 4;
        break;
    case 4:
        this->alpha[this->index] -= (1.0f / 30.0f);
        if (this->alpha[this->index] <= 0.0f) {
            this->alpha[this->index] = 0.0f;
            this->state = 5;
        }
        break;
    case 5:
        if (this->flags & 0x80000000) {
            CActBase * parent = this->getParentAction();
            if (parent != NULL) ((CMissionWindow *)parent)->ForgetPart(0x11);
        }
        this->SetDelete(this);
        this->SetDeleteChild(this->m_lpChild);
    }
}

// Address: 0x0010E750
// Status: matching
// Passes 0, 3, 5 and 8 draw the sprites, each grown by its size while it
// fades in.
// The alphas and sizes are the frame's, taken the part of the next frame's step that the ticks since have covered.
void CCountdown::DrawListDefault(unsigned phase) {
    float alpha[4];
    float size[4];
    float part = *TickRest(this, 0);
    for (int n = 0; n < 4; n++) {
        alpha[n] = this->alpha[n];
        size[n] = this->size[n];
    }
    if (part > 0.0f && this->state == 2) {
        float step = (this->mode == 0 ? (1.0f / 60.0f) : (1.0f / 30.0f)) * part;
        alpha[this->index] += step;
        if (alpha[this->index] >= 1.0f) alpha[this->index] = 1.0f;
        size[this->index] -= step;
        if (size[this->index] <= 0.0f) size[this->index] = 0.0f;
        if (this->mode == 0) {
            for (int n = 0; n < this->index; n++) {
                alpha[n] -= (1.0f / 30.0f) * part;
                if (alpha[n] < 0.0f) alpha[n] = 0.0f;
            }
        }
    } else if (part > 0.0f && this->state == 4) {
        alpha[this->index] -= (1.0f / 30.0f) * part;
        if (alpha[this->index] <= 0.0f) alpha[this->index] = 0.0f;
    }
    switch (phase) {
    case 0:
    case 3:
    case 5:
    case 8:
        if (this->state != 5) {
            g_pMGameGLInterface->SetDepthBias(-24.9f);
            PushIdentityMatrix();
            SetTranslateTransformedCoord(&this->position.x);
            for (int i = 0; i < 4; i++) {
                PushMatrix();
                if (this->sprites[i] != NULL) {
                    if (0.0f < alpha[i]) {
                        if (alpha[i] < 1.0f) this->sprites[i]->SetPartColour(rint(alpha[i] * 255.0f) << 24 | 0xFFFFFF);
                        if (alpha[i] > 0.0f) {
                            SetTranslateTransformedCoord(this->sprites[i]->meshes->nodeMatrix.m);
                            Scale(size[i] * 3.0f + 1.5f, size[i] * 3.0f + 1.5f, size[i] * 3.0f + 1.5f);
                            TranslateTransformed(this->sprites[i]->meshes->nodeMatrix.m);
                            this->sprites[i]->Draw(NULL, 0.0f);
                        }
                    }
                    if (0.0f < alpha[i] && alpha[i] < 1.0f) this->sprites[i]->SetPartColour(0xFFFFFFFF);
                }
                PopMatrix();
            }
            PopMatrix();
            g_pMGameGLInterface->SetDepthBias(0.0f);
        }
        break;
    case 7:
        this->m_fZ = 0.9f;
        break;
    }
}

// The uncovered pause runs the default state (a body the linker folded).
inline void CCountdown::Exec0UncoveredPause() {
    Exec0Default();
}

// Address: 0x0010E8D0
// Status: matching
// Symbol: ??_GCCountdown@@UAEPAXI@Z
// Compiler-generated scalar deleting destructor.

/* JSRF Decompilation: JSRF/Effect/CLensFlare.cpp
Object 0x00044940-0x0004A694: the sun lens-flare action
CLensFlare and CSunFlareSpawner, which creates it; LightStack, the stack
of light settings; CXboxSaveManager, the memory-unit save file code; Progress
and a group of drawing helpers.

Compile flags: /GF (read-only string pooling) instead of the default /Gf. The
original keeps its string literals in .rdata ("%s%s" at 0x001CAA7C), and only
with read-only literals does VC7 store the drive name "X:\\" as an immediate
(mov dword ptr [esp+n], 0x005C3A58), as CXboxSaveManager does; with /Gf it is
copied from the literal. All other claims of the unit compile the same either
way.

Progress: slots 5 and 6 (0x00047690, 0x00047820) draw through the member
function tables g_progressDrawFuncs and g_progressDrawAtFuncs (.data of this object) by
+0x10. Code that the original repeats inline (the texture of a part,
GetPartTexture, and the drawing kind of the last node, ReadDrawKind) is
written once as an inline helper.
*/

#include <string.h>
#include "CLensFlare.hpp"
#include "../Files/SaveData.hpp"
#include "../Mission/CMission.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "LightStack.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"
#include "../../MUSASHI/CDrawFactory.hpp"
#include "../../MUSASHI/CMGameGL.hpp"
#include "../Event/PlayerCamera.hpp"
#include "../Event/CEventCamera.hpp"
#include "../Core/TickRate.hpp"

float __fastcall Cos(int x);
float FSqrt(float x);
UINT  getMissionFlags5Inverted();
void getSmthFromInactiveMssnStg(int animGroup);
void * AllocVirtual(DWORD size);
void   virtualFree(void * ptr);
void __stdcall ReleaseGLHandle(UINT handle);
void __stdcall FreeAligned16(void * block);
int __stdcall CreateGLHandle(void * material);
void * __stdcall AllocAligned16(UINT size);
BOOL IsMeshVisible(DWORD flags, ProgressMesh * mesh);
void __fastcall vProd(D3DVECTOR * out, D3DVECTOR * v, float a);
extern const DWORD g_materialTextureOps[]; // texture stage 1 operations by material blend
extern const DWORD g_materialBlendFactors[][2]; // blend factors by material blend
extern const DWORD g_materialAnimPeriods[]; // animation frame lengths by material blend
extern DWORD g_progressLayouts[]; // vertex formats by Progress::+0x18
void DrawAnimated(struct Progress * progress, struct ProgressMesh * meshes, struct Motion * anim, float time, int kind);
extern UINT g_objectCount;

extern BOOL g_fogEnable;
extern BOOL g_alphaBlendEnabled;
extern BOOL g_lighting;
extern int  g_texIndexPerStage[4];
extern DWORD g_textureOps[4];

// XAPI

extern FlareElement g_flareElements[10];

extern FlareSettings g_flareSettings[2];

extern D3DVECTOR g_sunPositions[5];

extern float g_lensFlareQuad[4][5];

extern D3DVECTOR g_squareCorners[4];

extern LightSettings g_defaultLightPart;

extern LightStack g_lightStack;

extern D3DVECTOR4 g_partLightAxisX;

extern D3DVECTOR4 g_partLightAxisDown;

extern char g_saveFileName[];

extern WCHAR g_jsrfSaveGameName[];

// An object of 0x10 bytes that no code reads; its destructor is empty and is still registered at start
struct UnusedObject_MAYBE {
	BYTE bytes[0x10];

	~UnusedObject_MAYBE() { }
};

extern void HostLog(const char * format, ...);

// Whether the sun is covered, by what is drawn in front of it (the Vita's; host/device.cpp). The game asks the stage's
// collisions, which are not what is seen: many a building's upper walls have none, a wall is one from its front alone,
// and the line ends a thousand units away. In a stage of the city that missed up to a third of the places where a
// building hides the sun, and the glare shone through it. So a small patch, black and added to the picture, which
// changes nothing of it, is drawn where the sun is, behind all buildings and before the sky's shells (3700 units), and
// the graphics chip tells some frames later how much of it was seen.
extern "C" int HostCounted(int on);   // the draws until it is told 0 are counted; 0: it cannot count
extern "C" float HostSeen(void);      // the share of the picture's height squared that was seen, or below 0: not known
float HostFarScale();
static const float SUN_PATCH = 1.0f / 30.0f;   // its height, of the picture's
static BOOL s_sunPatchDrawn;   // the last one was on the picture
static BOOL s_sunSeen;         // what the chip said last: it holds while the sun is past the picture's edge

static void DrawSunPatch(CLensFlare * flare) {
	float wide = flare->projected[0] - 320.0f, high = flare->projected[1] - 240.0f;
	s_sunPatchDrawn = FALSE;
	// (the sun ahead and well on the picture, 16:9 at its widest: of one past its edges the chip sees nothing)
	if (flare->sunInView.z <= 0.0f || wide < -410.0f || wide > 410.0f || high < -230.0f || high > 230.0f || !HostCounted(1)) return;
	float farScale = HostFarScale();
	float away = 3600.0f * (farScale < 1.0f ? farScale : 1.0f);
	float edge[2] = { 320.0f, 480.0f };
	D3DVECTOR half, position;
	g_pMGameGLInterface->UnprojectHomogeneous(&half.x, edge, away);
	g_pMGameGLInterface->UnprojectHomogeneous(&position.x, flare->projected, away);
	BOOL fog = g_fogEnable;
	if (fog) g_pMGameGLInterface->setFogEnable(FALSE);
	IdentityMatrix();
	flare->DrawPoint(0, &position, 0xFF000000, (half.y < 0.0f ? -half.y : half.y) * SUN_PATCH, 0);
	if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(flare->layer1Texture)) {
		g_texIndexPerStage[0] = g_textureSlots.getTexIndex(flare->layer1Texture);
		g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(flare->layer1Texture));
	}
	flare->quadBuffer->DrawQuads(1);
	if (fog) g_pMGameGLInterface->setFogEnable(TRUE);
	HostCounted(0);
	s_sunPatchDrawn = TRUE;
}

// Address: 0x0018ADC0
// Status: matching
// Symbol: _$E1
// Address: 0x0018C9E0
// Status: matching
// Symbol: _$E2
// Address: 0x00251DB0
UnusedObject_MAYBE g_unusedObject_MAYBE;

// Address: 0x00044940
// Status: matching
// The derived part (0x44..0x948) is cleared first; the constructor's EH state
// covers the base class.
CLensFlare::CLensFlare(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, DWORD stageId,
                           int settingsIndex, D3DVECTOR * sunPosition, DWORD layers, BOOL fixedView) :
	CActBase(lpParent, ActID, ActFlag) {
	g_lpActMan->GetAction(eACTID_FILEMANAGER);
	memset(&this->flags_MAYBE, 0, sizeof *this - sizeof(CActBase));
	this->stageId  = stageId;
	this->fixedView = fixedView;
	this->layers = layers;
	this->drawStyle = 0;
	if (sunPosition != NULL) {
		this->sunGiven      = TRUE;
		this->sunPosition.x = sunPosition->x;
		this->sunPosition.y = sunPosition->y;
		this->sunPosition.z = sunPosition->z;
	}
	if (this->quadBuffer == NULL) {
		g_drawFactory->CreateQuadBuffer(5, 5, 0, &this->quadBuffer);
		this->quadBuffer->RefillCopy((const DWORD *)g_lensFlareQuad, 1);
	}
	this->settings = g_flareSettings[settingsIndex];
	this->elements = new FlareElement[3];
	memset(this->elements, 0, sizeof(FlareElement) * 3);
	this->elements[0] = g_flareElements[0];
	this->elements[1] = g_flareElements[1];
	this->elements[2] = g_flareElements[2];
	this->vertices = new FlareVertex[3];
	memset(this->vertices, 0, sizeof(FlareVertex) * 3);
	this->cosFadeStart = Cos(0x271C);
	this->cosFadeEnd = Cos(0x38E3);
	this->filesPending = TRUE;
}

// Address: 0x00044AE0
// Status: matching
CLensFlare::~CLensFlare() {
	if (this->elements != NULL) {
		delete this->elements;
	}
	if (this->vertices != NULL) {
		delete this->vertices;
	}
	if (this->billboardQuads != NULL) {
		delete this->billboardQuads;
	}
	if (this->billboardVertices != NULL) {
		while (this->billboardVertices->Release() != 0) {
		}
	}
	if (this->quadBuffer != NULL) {
		while (this->quadBuffer->Release() != 0) {
		}
		this->quadBuffer = NULL;
	}
}

// Address: 0x00044BA0
// Status: matching
// Counts the fade timer down; when it runs out a fade in (3) becomes visible
// (1) and a fade out (4) hidden (2). The three flare elements grow one step
// per frame, ten frames apart.
void CLensFlare::UpdateFade() {
	if (this->timer != 0) {
		int t = this->timer - 1;
		this->timer = t;
		if (t <= 0) {
			if (this->state == 3) {
				this->state = 1;
			}
			if (this->state == 4) {
				this->state = 2;
			}
		}
		if (this->settings.drawElements) {
			int n;
			n = 6;
			if (t >= 0) {
				n = 6 - t;
				if (n < 0) {
					n = 0;
				}
			}
			this->elements[0].fadeStep = n;
			t = this->timer - 10;
			n = 6;
			if (t >= 0) {
				n = 6 - t;
				if (n < 0) {
					n = 0;
				}
			}
			this->elements[1].fadeStep = n;
			t = this->timer - 20;
			n = 6;
			if (t >= 0) {
				n = 6 - t;
				if (n < 0) {
					n = 0;
				}
			}
			this->elements[2].fadeStep = n;
		}
	}
}

// Slot 4: not in this object's code; folded into the identical body at
// 0x000AECC0 (CActBase::callExec0Default)
inline void CLensFlare::Exec0Event() {
	this->Exec0Default();
}

// Address: 0x00046320
// Status: matching
// CLensFlare::`scalar_deleting_destructor', generated with the vtable of
// the constructor 0x00044940; the destructor body is at 0x00044AE0.

// Slots 11 and 14: folded into the identical body at 0x000AEE80
inline void CLensFlare::Exec1FreezeCam() {
	this->Exec1Default();
}

inline void CLensFlare::Exec1UncoveredPause() {
	this->Exec1Default();
}

// Address: 0x00046340
// Status: matching
// Places the sun along the light direction unless the constructor fixed it,
// and computes how directly the camera looks at it.
void CLensFlare::UpdateSunPosition() {
	CActBase * parent = this->getParentAction();
	if (parent != NULL) {
		D3DVECTOR * camera = (D3DVECTOR *)((CDrawBase *)parent)->cameraPosition;
		this->cameraPosition.x = camera->x;
		this->cameraPosition.y = camera->y;
		this->cameraPosition.z = camera->z;
	}
	if (g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xE7) != NULL) {
		D3DVECTOR dir;
		if (!this->sunGiven) {
			LightSettings light;
			g_stageRegions.GetLightSettings(&this->cameraPosition, &light);
			dir.x = -light.lightDirection1.x;
			dir.y = -light.lightDirection1.y;
			dir.z = -light.lightDirection1.z;
			Normalize(&dir);
			this->sunPosition.x = dir.x * 1000.0f + this->cameraPosition.x;
			this->sunPosition.y = dir.y * 530.0f + this->cameraPosition.y;
			this->sunPosition.z = dir.z * 1000.0f + this->cameraPosition.z;
			this->modelPosition.x = dir.x * 10.0f + this->cameraPosition.x;
			this->modelPosition.y = dir.y * 5.2999997f + this->cameraPosition.y;
			this->modelPosition.z = dir.z * 10.0f + this->cameraPosition.z;
		} else {
			dir.x = this->sunPosition.x - this->cameraPosition.x;
			dir.y = this->sunPosition.y - this->cameraPosition.y;
			dir.z = this->sunPosition.z - this->cameraPosition.z;
			Normalize(&dir);
		}
		D3DVECTOR view;
		PushMatrix();
		LoadMatrix(this->viewMatrix);
		TransformNormal(&view.x, &dir.x);
		PopMatrix();
		Normalize(&view);
		this->viewCos = (view.x + view.y) * 0.0f + view.z;
	}
}

// Address: 0x000464C0
// Status: matching
// Advances the visibility state from the collision result. Cases 0, 2, 3 and
// 4 break to the common reload of the state, which VC7 copies into each case
// (in case 0 forwarded from the stored register: inc ecx; mov [esi+0x48], ecx;
// mov eax, ecx); a return in case 0 gives lea eax, [ecx+1].
int CLensFlare::UpdateVisibility() {
	if (!(this->viewCos >= this->cosFadeEnd)) {
		this->state = 0;
		this->timer = 0;
		s_sunSeen = s_sunPatchDrawn = FALSE;   // (covered until it is seen: it comes in in six frames)
		return 0;
	}
	BOOL hidden = IsOccluded();
	switch (this->state) {
		case 0:
			this->state = hidden ? 2 : 1;
			break;
		case 1:
			if (hidden) {
				this->state = 4;
				this->timer = 30;
				return 4;
			}
			break;
		case 2:
			if (!hidden) {
				this->state = 3;
				this->timer = 6;
			}
			break;
		case 3:
			if (hidden) {
				this->state = 4;
				this->timer = (6 - this->timer) * 5;
			}
			break;
		case 4:
			if (!hidden) {
				this->timer = (30 - this->timer) / 5;
				this->state = 3;
			}
			break;
	}
	return this->state;
}

// Address: 0x000465B0
// Status: matching
// The sun follows the camera every tick; the boxes toward it are asked for once a frame (frame), and Exec1Default reads
// them then.
static void UpdateFlare(CLensFlare * flare, BOOL frame) {
	if (flare->filesPending && FileCheck(eFILETYPE_EFFECT, flare->stageId)) {
		flare->layer1Texture = (UINT)(size_t)FileGet(eFILETYPE_EFFECT, flare->stageId, 1, 0);
		flare->layer2Texture = (UINT)(size_t)FileGet(eFILETYPE_EFFECT, flare->stageId, 1, 1);
		flare->filesPending = FALSE;
		HostLog("flare: the sun's pictures of stage file %lu are there", (unsigned long)flare->stageId);
	} else if (flare->filesPending) {
		static DWORD told = (DWORD)-1;
		if (told != flare->stageId) HostLog("flare: no effect file %lu is loaded: the sun has no pictures", (unsigned long)(told = flare->stageId));
	}
	if (!flare->fixedView) {
		flare->UpdateSunPosition();
		if (flare->state != 0 && frame) {
			flare->QueueSunQueries();
		}
	}
}

void CLensFlare::Exec0Default() {
	TICK_EVERY(this);
	UpdateFlare(this, g_frame);
}

// Address: 0x00046630
// Status: matching
void CLensFlare::Exec1Default() {
	// The fade's timer counts frames; between them the flare fades on by the part of a frame gone since
	// (ComputeFlareColours takes it off the timer).
	float * part = TickRest(this, 0);
	if (!g_frame) {
		*part += g_step;
		return;
	}
	*part = 0.0f;
	if (!this->fixedView && UpdateVisibility()) {
		UpdateFade();
	}
}

// Address: 0x00044C40
// Status: matching
// Normalizes v (does not use this).
void CLensFlare::Normalize(D3DVECTOR * v) {
	float f = 1.0f / FSqrt(v->x * v->x + v->y * v->y + v->z * v->z);
	v->x = f * v->x;
	v->y = f * v->y;
	v->z = f * v->z;
}

// Address: 0x00044C90
// Status: matching
// Splits the line from the camera to the sun into boxes of about 100 units
// (at most 30) and queues a collision query for each.
void CLensFlare::QueueSunQueries() {
	float dx = this->sunPosition.x - this->cameraPosition.x;
	float dy = this->sunPosition.y - this->cameraPosition.y;
	float dz = this->sunPosition.z - this->cameraPosition.z;
	this->queryCount = 1 - (int)(FSqrt(dx * dx + dy * dy + dz * dz) * -0.01f);
	if (this->queryCount > 30) {
		this->queryCount = 30;
	}
	D3DVECTOR step;
	step.x = (this->sunPosition.x - this->cameraPosition.x) / (float)this->queryCount;
	step.y = (this->sunPosition.y - this->cameraPosition.y) / (float)this->queryCount;
	step.z = (this->sunPosition.z - this->cameraPosition.z) / (float)this->queryCount;
	for (int i = 0; i < this->queryCount; i++) {
		D3DVECTOR a;
		D3DVECTOR b;
		a.x = step.x * (float)i + this->cameraPosition.x;
		a.y = step.y * (float)i + this->cameraPosition.y;
		a.z = step.z * (float)i + this->cameraPosition.z;
		b.x = step.x * (float)(i + 1) + this->cameraPosition.x;
		b.y = step.y * (float)(i + 1) + this->cameraPosition.y;
		b.z = step.z * (float)(i + 1) + this->cameraPosition.z;
		this->queries[i].mask = 0xFFFF;
		this->queries[i].bounds.min.x = a.x < b.x ? a.x : b.x;
		this->queries[i].bounds.min.y = a.y < b.y ? a.y : b.y;
		this->queries[i].bounds.min.z = a.z < b.z ? a.z : b.z;
		this->queries[i].bounds.max.x = a.x > b.x ? a.x : b.x;
		this->queries[i].bounds.max.y = a.y > b.y ? a.y : b.y;
		this->queries[i].bounds.max.z = a.z > b.z ? a.z : b.z;
		g_collisionManager.addQuery(&this->queries[i], -1);
	}
}

// Address: 0x00044E80
// Status: matching
// TRUE if any queued box hit stage geometry.
BOOL CLensFlare::IsOccluded() {
	float seen = HostSeen();
	if (s_sunPatchDrawn && seen >= 0.0f) s_sunSeen = seen >= 0.3f * SUN_PATCH * SUN_PATCH;
	if (HostCounted(0)) return !s_sunSeen;
	SegmentHits out;
	for (int i = 0; i < this->queryCount; i++) {
		CollisionQuery * query = &this->queries[i];
		if (query->results.stageResultCnt > 0 || query->results.objectResultCnt > 0) {
			D3DVECTOR from = query->bounds.min, to = query->bounds.max;
			if (this->sunPosition.x < this->cameraPosition.x) from.x = query->bounds.max.x, to.x = query->bounds.min.x;
			if (this->sunPosition.y < this->cameraPosition.y) from.y = query->bounds.max.y, to.y = query->bounds.min.y;
			if (this->sunPosition.z < this->cameraPosition.z) from.z = query->bounds.max.z, to.z = query->bounds.min.z;
			if (g_collisionManager.TraceSegment(&query->results, &from, &to, &out, 0xFFFF, -1)) {
				return TRUE;
			}
		}
	}
	return FALSE;
}

// Linear interpolation from x0 (s = 0) to x1 (s = 1). Inlined: its
// arguments go through stack slots, which the original's spills of t, 1 - t
// and k show.
static inline float Interpolate(float s, float x0, float x1) {
	return (1.0f - s) * x0 + s * x1;
}

// Address: 0x00044F00
// Status: matching
// Alpha of the two flare layers from how close the sun is to the view
// direction and the fade state.
void CLensFlare::ComputeFlareColours(D3DCOLOR * out1, D3DCOLOR * out2) {
	float t = this->viewCos < this->cosFadeStart
		? (this->cosFadeStart - this->viewCos) / (this->cosFadeStart - this->cosFadeEnd)
		: 0.0f;
	float a;
	float b;
	float k;
	switch (this->state) {
		case 3:
			// A fade in begun the frame after a fade out (the timer still 30) has a timer of 0, which never counts down:
			// the state stays 3, fully faded in. The part of a frame gone since must not be taken off that 0: the
			// alpha went past 255 and wrapped to nothing, so the glare showed on the frame's tick alone.
			k = ((float)this->timer - *TickRest(this, 0)) * (1.0f / 6.0f);
			if (k < 0.0f) k = 0.0f;
			a = Interpolate(t, k, 1.0f);
			b = Interpolate(t, 1.0f - k, 1.0f);
			break;
		case 4:
			k = ((float)this->timer - *TickRest(this, 0)) * (1.0f / 30.0f);
			a = Interpolate(t, 1.0f - k, 1.0f);
			b = Interpolate(t, k, 1.0f);
			break;
		default:
			b = t;
			a = t;
			break;
	}
	int alpha = (int)Interpolate(a, 255.0f, 0.0f);
	if (alpha < 0) {
		alpha = 0;
	}
	*out1 = (this->settings.colour & 0xFFFFFF) + (alpha << 24);
	alpha = (int)Interpolate(b, 255.0f, 0.0f);
	if (alpha < 0) {
		alpha = 0;
	}
	*out2 = (this->settings.colour & 0xFFFFFF) + (alpha << 24);
}

// Address: 0x00045040
// Status: matching
// Writes one point vertex and uploads the vertex array.
void CLensFlare::DrawPoint(int index, D3DVECTOR * position, D3DCOLOR colour, float size, DWORD angle) {
	this->vertices[index].position.x = position->x;
	this->vertices[index].position.y = position->y;
	this->vertices[index].position.z = position->z;
	this->vertices[index].scaleY   = size;
	this->vertices[index].scaleX   = size;
	this->vertices[index].angle   = angle;
	this->vertices[index].colour     = colour;
	this->vertices[index].block   = 0;
	this->quadBuffer->FillQuads((const QuadDesc *)this->vertices, 1, sizeof(FlareVertex));
}

// Address: 0x000450E0
// Status: matching
// Writes quad index of the vertex buffer at 0x93C as two triangles (six
// vertices; the fourth and fifth repeat the third and second), the corners
// being the position plus size times the axis vectors in axes.
void CLensFlare::WriteQuad(int index, D3DVECTOR * position, D3DCOLOR colour, float size, float * axes) {
	FlareQuadVertex * v = &this->billboardQuads[index * 6];
	v->position.x = size * axes[6] + position->x;
	v->position.y = size * axes[7] + position->y;
	v->position.z = size * axes[8] + position->z;
	v->colour = colour;
	v->u      = 0.0f;
	v->v      = 1.0f;
	v++;
	v->position.x = size * axes[9] + position->x;
	v->position.y = size * axes[10] + position->y;
	v->position.z = size * axes[11] + position->z;
	v->colour = colour;
	v->u      = 1.0f;
	v->v      = 1.0f;
	v++;
	v->position.x = size * axes[0] + position->x;
	v->position.y = size * axes[1] + position->y;
	v->position.z = size * axes[2] + position->z;
	v->colour = colour;
	v->u      = 0.0f;
	v->v      = 0.0f;
	v++;
	*v = this->billboardQuads[index * 6 + 2];
	v++;
	*v = this->billboardQuads[index * 6 + 1];
	v++;
	v->position.x = size * axes[3] + position->x;
	v->position.y = size * axes[4] + position->y;
	v->position.z = size * axes[5] + position->z;
	v->colour = colour;
	v->u      = 1.0f;
	v->v      = 0.0f;
}

// Address: 0x00045220
// Status: matching
// Drawing style 0: the sun as one point sprite per layer, in screen space;
// or, when the position is fixed, one sprite at the sun relative to the
// camera.
void CLensFlare::DrawPointSprites() {
	D3DCOLOR  colour1;
	D3DCOLOR  colour2;
	D3DVECTOR position;
	if (!this->fixedView) {
		IdentityMatrix();
		ComputeFlareColours(&colour1, &colour2);
		g_pMGameGLInterface->UnprojectHomogeneous(&position.x, this->projected, 10.0f);
		if ((this->layers & 1) && (this->state == 4 || this->state == 3 || this->state == 1)) {
			DrawPoint(0, &position, colour1, 9.0f, 0);
			if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->layer1Texture)) {
				g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->layer1Texture);
				g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->layer1Texture));
			}
			this->quadBuffer->DrawQuads(1);
		}
		// (the second is a faint halo that stays over whatever covers the sun, the original's: not where it is known to
		// be covered by what is seen)
		if ((this->layers & 2) && !HostCounted(0) && (this->state == 4 || this->state == 3 || this->state == 2)) {
			DrawPoint(0, &position, colour2, 9.0f, 0);
			if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->layer2Texture)) {
				g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->layer2Texture);
				g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->layer2Texture));
			}
			this->quadBuffer->DrawQuads(1);
		}
	} else {
		PlayerCamera * camera = (PlayerCamera *)this->getParentAction();
		position = this->sunPosition;
		position.x += camera->trackingCameraPos.x;
		position.y += camera->trackingCameraPos.y;
		position.z += camera->trackingCameraPos.z;
		DrawPoint(0, &position, 0xFFFFFFFF, this->settings.size, 0);
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->layer1Texture)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->layer1Texture);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->layer1Texture));
		}
		this->quadBuffer->DrawQuads(1);
	}
}

// Address: 0x00045450
// Status: matching
// Drawing style 1: the sun as a camera-facing quad per layer. The corners of
// a unit square (g_squareCorners) are turned by the inverse view rotation.
void CLensFlare::DrawBillboardQuads() {
	void *    lock = NULL;
	float     m[16];
	D3DCOLOR  colour1;
	D3DCOLOR  colour2;
	D3DVECTOR screen;
	D3DVECTOR axes[4];
	D3DVECTOR center;
	IdentityMatrix();
	PushMatrix();
	LoadMatrix(this->viewMatrix);
	InverseMatrix();
	StoreMatrix(m);
	PopMatrix();
	axes[0].x = g_squareCorners[0].x * m[0] + g_squareCorners[0].y * m[4] + g_squareCorners[0].z * m[8];
	axes[0].y = g_squareCorners[0].x * m[1] + g_squareCorners[0].y * m[5] + g_squareCorners[0].z * m[9];
	axes[0].z = g_squareCorners[0].x * m[2] + g_squareCorners[0].y * m[6] + g_squareCorners[0].z * m[10];
	axes[1].x = g_squareCorners[1].x * m[0] + g_squareCorners[1].y * m[4] + g_squareCorners[1].z * m[8];
	axes[1].y = g_squareCorners[1].x * m[1] + g_squareCorners[1].y * m[5] + g_squareCorners[1].z * m[9];
	axes[1].z = g_squareCorners[1].x * m[2] + g_squareCorners[1].y * m[6] + g_squareCorners[1].z * m[10];
	axes[2].x = g_squareCorners[2].x * m[0] + g_squareCorners[2].y * m[4] + g_squareCorners[2].z * m[8];
	axes[2].y = g_squareCorners[2].x * m[1] + g_squareCorners[2].y * m[5] + g_squareCorners[2].z * m[9];
	axes[2].z = g_squareCorners[2].x * m[2] + g_squareCorners[2].y * m[6] + g_squareCorners[2].z * m[10];
	axes[3].x = g_squareCorners[3].x * m[0] + g_squareCorners[3].y * m[4] + g_squareCorners[3].z * m[8];
	axes[3].y = g_squareCorners[3].x * m[1] + g_squareCorners[3].y * m[5] + g_squareCorners[3].z * m[9];
	axes[3].z = g_squareCorners[3].x * m[2] + g_squareCorners[3].y * m[6] + g_squareCorners[3].z * m[10];
	screen = g_squareCorners[3];
	ComputeFlareColours(&colour1, &colour2);
	g_pMGameGLInterface->UnprojectHomogeneous(&screen.x, this->projected, 10.0f);
	PushMatrix();
	LoadMatrix(m);
	TransformVertex(&center.x, &screen.x);
	PopMatrix();
	if (this->state == 4 || this->state == 3 || this->state == 1) {
		WriteQuad(0, &center, colour1, this->settings.size, &axes[0].x);
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->layer1Texture)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->layer1Texture);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->layer1Texture));
		}
		this->billboardVertices->LockVertices((BYTE * *)&lock, 0);
		*(FlareQuad *)lock = *(FlareQuad *)this->billboardQuads;
		this->billboardVertices->UnlockVertices();
		g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
		g_pMGameGLInterface->SetVertexShader(0x142, 0x18);
		g_pMGameGLInterface->setMaterial(7);
		this->billboardVertices->SelectVertexShader();
		this->billboardVertices->SetStreamSource(0);
		this->billboardVertices->DrawTriangleList(2);
	}
	if (this->state == 4 || this->state == 3 || this->state == 2) {
		WriteQuad(0, &center, colour2, 15.0f, &axes[0].x);
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->layer2Texture)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->layer2Texture);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->layer2Texture));
		}
		this->billboardVertices->LockVertices((BYTE * *)&lock, 0);
		*(FlareQuad *)lock = *(FlareQuad *)this->billboardQuads;
		this->billboardVertices->UnlockVertices();
		g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
		g_pMGameGLInterface->SetVertexShader(0x142, 0x18);
		g_pMGameGLInterface->setMaterial(7);
		this->billboardVertices->SelectVertexShader();
		this->billboardVertices->SetStreamSource(0);
		this->billboardVertices->DrawTriangleList(2);
	}
}

// Address: 0x00045910
// Status: matching
// Drawing style 2: the sun as a model (sunModel) placed at 0x90 and turned
// to face the camera. The distance to the sun is computed and not used, as is
// the transformed screen position.
void CLensFlare::DrawSunModel() {
	D3DCOLOR  colour2;
	D3DCOLOR  colour1;
	D3DVECTOR scale;
	D3DVECTOR screen;
	D3DVECTOR center;
	float     rotation[16];
	float     view[16];
	g_lpActMan->GetAction(eACTID_FILEMANAGER);
	scale.x = 9.0f;
	scale.y = 9.0f;
	scale.z = 9.0f;
	PushMatrix();
	LoadMatrix(this->viewMatrix);
	InverseMatrix();
	StoreMatrix(view);
	StoreMatrix(rotation);
	PopMatrix();
	rotation[12] = 0.0f;
	rotation[13] = 0.0f;
	rotation[14] = 0.0f;
	ComputeFlareColours(&colour1, &colour2);
	g_pMGameGLInterface->SetMaterialPart(this->sunModel->meshes->parts->texture, 4, 0);
	g_pMGameGLInterface->SetMaterialPart(this->sunModel->meshes->parts->texture, 8, 0xFFFFFF);
	this->sunModel->flags &= ~8;
	g_pMGameGLInterface->SetMaterialPart(this->sunModel->meshes->parts->texture, 4, 0);
	g_pMGameGLInterface->SetMaterialPart(this->sunModel->meshes->parts->texture, 8, 0xFFFFFF);
	this->sunModel->flags &= ~8;
	g_pMGameGLInterface->SetMaterialPart(this->sunModel->meshes->parts->texture, 1, colour1);
	g_pMGameGLInterface->SetMaterialPart(this->sunModel->meshes->parts->texture, 1, colour2);
	g_pMGameGLInterface->UnprojectHomogeneous(&screen.x, this->projected, 10.0f);
	PushMatrix();
	LoadMatrix(view);
	TransformVertex(&center.x, &screen.x);
	PopMatrix();
	PushMatrix();
	float dx = this->sunPosition.x - this->cameraPosition.x;
	float dy = this->sunPosition.y - this->cameraPosition.y;
	float dz = this->sunPosition.z - this->cameraPosition.z;
	FSqrt(dx * dx + dy * dy + dz * dz);
	SetTranslateTransformedCoord(&this->modelPosition.x);
	MultiMatrix(rotation);
	ScaleCoord(&scale.x);
	if (this->state == 4 || this->state == 3 || this->state == 1) {
		this->sunModel->Draw(0, 0);
	}
	if (this->state == 4 || this->state == 3 || this->state == 2) {
		this->sunModel->Draw(0, 0);
	}
	PopMatrix();
}

// Address: 0x00045B70
// Status: matching
// Draws the three flare elements along the line from the sun through the
// screen centre, sized and coloured by how close the sun is to the centre of
// the view.
void CLensFlare::DrawElements() {
	int i;
	for (i = 0; i < 2; i++) {
		this->elements[i] = g_flareElements[i];
	}
	this->elements[2] = g_flareElements[2];
	if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->layer2Texture)) {
		g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->layer2Texture);
		g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->layer2Texture));
	}
	for (i = 0; i < 3; i++) {
		float     screen[2];
		D3DVECTOR position;
		screen[0] = this->elements[i].scale * this->screenOffsetX + 320.0f;
		screen[1] = this->elements[i].scale * this->screenOffsetY + 240.0f;
		g_pMGameGLInterface->UnprojectHomogeneous(&position.x, screen, 10.0f);
		float t = (1.0f - this->viewCos) / (1.0f - this->cosFadeStart);
		if (t > 1.0f) {
			t = 1.0f;
		}
		D3DCOLOR colour = ((((((int)Interpolate(t, (float)((this->elements[i].colourCentre >> 24) & 0xFF), (float)((this->elements[i].colourEdge >> 24) & 0xFF)) << 8)
		                  | (int)Interpolate(t, (float)((this->elements[i].colourCentre >> 16) & 0xFF), (float)((this->elements[i].colourEdge >> 16) & 0xFF))) << 8)
		                  | (int)Interpolate(t, (float)((this->elements[i].colourCentre >> 8) & 0xFF), (float)((this->elements[i].colourEdge >> 8) & 0xFF))) << 8)
		                  | (int)Interpolate(t, (float)(int)(this->elements[i].colourCentre & 0xFF), (float)(int)(this->elements[i].colourEdge & 0xFF));
		DrawPoint(0, &position, colour, Interpolate(t, this->elements[i].sizeCentre, this->elements[i].sizeEdge), 0);
		this->quadBuffer->BeginQuads();
		this->quadBuffer->FillQuads((const QuadDesc *)this->vertices, 1, sizeof(FlareVertex));
		this->quadBuffer->EndQuads();
		this->quadBuffer->DrawQuads(1);
	}
}

// Address: 0x00045DB0
// Status: matching
void CLensFlare::Exec1Event() {
	if (this->stageId == 100) {
		this->Exec1Default();
	}
}

// Address: 0x00045DC0
// Status: matching
// Builds the view matrix from the parent's camera, projects the sun and draws
// the flare with additive blending. Draw lists 2, 7 and 12 only set the sort
// depth.
void CLensFlare::DrawListDefault(unsigned drawPass) {
	PlayerCamera * camera = (PlayerCamera *)this->getParentAction();
	if (drawPass == 2 || drawPass == 7 || drawPass == 12) {
		this->m_fZ = 9.0f;
		return;
	}
	if (!this->fixedView) {
		PushIdentityMatrix();
		LookAt(&camera->trackingCameraPos.x, &camera->fpCameraPos.x, camera->finalRoll);
		StoreMatrix(this->viewMatrix);
		PopMatrix();
		if (this->state == 0) {
			return;
		}
		PushMatrix();
		LoadMatrix(this->viewMatrix);
		TransformVertex(&this->sunInView.x, &this->sunPosition.x);
		PopMatrix();
		g_pMGameGLInterface->projectHomogeneous(this->projected, &this->sunInView);
		this->screenOffsetX = this->projected[0] - 320.0f;
		this->screenOffsetY = this->projected[1] - 240.0f;
	}
	if (g_alphaBlendEnabled != TRUE) {
		g_alphaBlendEnabled = TRUE;
		g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
	}
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
	g_pMGameGLInterface->SetDepthWriteEnable(FALSE);
	g_pMGameGLInterface->SetBlendFunc(0x302, 1);
	PushMatrix();
	if (!this->fixedView && !this->filesPending) DrawSunPatch(this);
	if (this->state != 0 || this->fixedView == TRUE) {
		switch (this->drawStyle) {
			case 0:
				DrawPointSprites();
				break;
			case 1:
				DrawBillboardQuads();
				break;
			case 2:
				DrawSunModel();
				break;
		}
	}
	if (this->settings.drawElements && this->state != 2) {
		DrawElements();
	}
	PopMatrix();
	g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
	g_pMGameGLInterface->SetDepthWriteEnable(TRUE);
}

// Address: 0x00045FB0
// Status: matching
// As DrawListDefault, with the event camera; the render states are only set
// when the camera is live.
void CLensFlare::DrawListEvent(unsigned drawPass) {
	CEventCamera * camera = (CEventCamera *)this->getParentAction();
	if (drawPass == 2 || drawPass == 7 || drawPass == 12) {
		this->m_fZ = 9.0f;
		return;
	}
	if (!this->fixedView) {
		PushIdentityMatrix();
		LookAt(&camera->from.x, &camera->to.x, camera->angle);
		StoreMatrix(this->viewMatrix);
		PopMatrix();
		if (this->state == 0) {
			return;
		}
		PushMatrix();
		LoadMatrix(this->viewMatrix);
		TransformVertex(&this->sunInView.x, &this->sunPosition.x);
		PopMatrix();
		g_pMGameGLInterface->projectHomogeneous(this->projected, &this->sunInView);
		this->screenOffsetX = this->projected[0] - 320.0f;
		this->screenOffsetY = this->projected[1] - 240.0f;
		if (g_alphaBlendEnabled != TRUE) {
			g_alphaBlendEnabled = TRUE;
			g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
		}
		if (g_lighting != FALSE) {
			g_lighting = FALSE;
			g_pMGameGLInterface->setLighting(FALSE);
		}
	}
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
	g_pMGameGLInterface->SetDepthWriteEnable(FALSE);
	g_pMGameGLInterface->SetBlendFunc(0x302, 1);
	PushMatrix();
	if (!this->fixedView && !this->filesPending) DrawSunPatch(this);
	if (this->state != 0) {
		switch (this->drawStyle) {
			case 0:
				DrawPointSprites();
				break;
			case 1:
				DrawBillboardQuads();
				break;
			case 2:
				DrawSunModel();
				break;
		}
	}
	if (this->settings.drawElements && this->state != 2) {
		DrawElements();
	}
	PopMatrix();
	g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
	g_pMGameGLInterface->SetDepthWriteEnable(TRUE);
}

// Address: 0x000461A0
// Status: matching
// Slots 12 and 15 of the vtable share this body; the linker folded the two
// identical inline functions.
void CLensFlare::DrawListFreezeCam(unsigned drawPass) {
	UpdateFlare(this, TRUE);   // Exec0Default's body, from a draw: not as a tick's part
}

// Address: 0x000461B0
// Status: matching
// Creates the sun flare for the stages that have one, when the mission flags
// allow it. The constructor takes a fourth argument (ret 0x10) it does not
// use.
CSunFlareSpawner::CSunFlareSpawner(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, DWORD unused) :
	CActBase(lpParent, ActID, ActFlag) {
	DWORD stageIdMinor = 0;
	DWORD stageIdMajor = 0;
	CMission * mssn = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (getMissionFlags5Inverted() & 0x400) {
		if (mssn != NULL) {
			stageIdMajor = (mssn->stageId >> 16) & 0xFFFF;
			stageIdMinor = mssn->stageId & 0xFFFF;
		}
		switch (stageIdMajor) {
			case 0:
			case 1:
				new CLensFlare(this->getParentAction(), eACTID_NOTINDEXED, (eACTFLAG)0x110, stageIdMajor, 0, NULL, 3, FALSE);
				break;
			case 2:
				if (stageIdMinor == 1 || stageIdMinor == 3) {
					break;
				}
				new CLensFlare(this->getParentAction(), eACTID_NOTINDEXED, (eACTFLAG)0x110, 2, 0, NULL, 3, FALSE);
				break;
			case 3:
				break;
			case 4:
				if (stageIdMinor != 2) {
					break;
				}
				new CLensFlare(this->getParentAction(), eACTID_NOTINDEXED, (eACTFLAG)0x110, 4, 1, &g_sunPositions[4], 3, TRUE);
				break;
		}
	}
}

// Slot 15, folded into DrawListFreezeCam (0x000461A0)
inline void CLensFlare::DrawListUncoveredPause(unsigned drawPass) {
	UpdateFlare(this, TRUE);
}

// Address: 0x00046310
// Status: matching
CSunFlareSpawner::~CSunFlareSpawner() {
}

// Address: 0x00046650
// Status: matching
// CSunFlareSpawner::`scalar_deleting_destructor', generated with the vtable
// of the constructor 0x000461B0; the destructor body is at 0x00046310.


/* JSRF Decompilation: JSRF/Hud/CPlayerMarker.cpp
Object 0x000BE1B0-0x000BF0B6 (only 0x000BE1B0-0x000BEA7D are written here):
the action CPlayerMarker (vtable 0x001CDB20) and the helper CMarkCamera
(vtable 0x001CDB60) that its constructor makes.
Functions are in original address order except the constructor, defined first.
*/

#include "CPlayerMarker.hpp"
#include "../CMusashi.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"

// File statics after g_stageObjectRng. Plain statics matter: reached through a cast of the address of
// another global, VC7 assumes the stores through this alias them and keeps their order.
// Address: 0x00257C84
static float g_bobOffset = 0;
// Address: 0x00257C88
static int g_bobAngle = 0;
// Address: 0x00257C8C
static float g_bumpEnvMatrix[4] = { 0 };
// Address: 0x00257C9C
static UINT g_bumpEnvFlags = 0;

// The record of the stage object file that the constructor copies (static
// to the object) and the indices that select it
// Address: 0x00257CA0
static PlayerMarkerRecord g_markRecord = { 0 };
// Address: 0x00257CD4
static UINT g_markRecordEntry = 0;
// Address: 0x00257CD8
static UINT g_markFileIndex = 0;
// Address: 0x00257CDC
static UINT g_markFile = 0;

// A vertex of the mark (0x18 bytes)
struct MarkVertex {
	float x, y, z;
	DWORD color;
	float u, v;
};

// Address: 0x000BEA80
// Status: matching
// Defined first on purpose; see the unit header. Copies the placement and the
// record it selects, and makes the model, the collision object (registered
// once) and, for the records of kind 1, the boxes that follow the object,
// each a collider of eight corners moved by the placement. When the record
// asks for it the action also makes the mark: the helper that renders it
// (CMarkCamera, constructor inline) and the vertex buffer it is drawn with,
// four vertices of 25 units around the origin. Without a model the action
// deletes itself.
CPlayerMarker::CPlayerMarker(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, StageObjectPlacement * placement)
	: CActBase(lpParent, ActID, Flags) {
	this->placement = *placement;
	this->placementPtr = &this->placement;
	this->position.x = this->placementPtr->position.x;
	this->position.y = this->placementPtr->position.y;
	this->position.z = this->placementPtr->position.z;
	this->angles[0] = this->placementPtr->angles[0];
	this->angles[1] = this->placementPtr->angles[1];
	this->angles[2] = this->placementPtr->angles[2];
	this->scale[0] = this->placementPtr->scale[0];
	this->scale[1] = this->placementPtr->scale[1];
	this->scale[2] = this->placementPtr->scale[2];
	this->textureTransform[0] = 1.0f;
	this->textureTransform[4] = 1.0f;
	this->textureTransform[1] = 0.0f;
	this->textureTransform[2] = 0.0f;
	this->textureTransform[3] = 0.0f;
	this->phase = 0.0f;
	for (int i = 0; i < 6; i++) {
		this->boxes[i].parts = NULL;
	}
	g_markFile = this->placementPtr->id >> 10;
	if (g_markFile < 5) {
		g_markFileIndex = g_markFile + 1;
	} else {
		g_markFileIndex = 0;
	}
	g_markRecordEntry = this->placementPtr->id - (g_markFile << 10);
	this->recordTable = FileGet(eFILETYPE_STAGEOBJ, g_markFileIndex, 5, 0xF);
	g_markRecord = ((PlayerMarkerRecord *)this->recordTable)[g_markRecordEntry];
	this->bumpScaleX = g_markRecord.tuning[0];
	this->bumpScaleY = g_markRecord.tuning[1];
	this->phaseStep = g_markRecord.tuning[2];
	this->bobAmplitude = g_markRecord.tuning[3];
	this->markHeight = g_markRecord.tuning[4];
	this->hasMark = g_markRecord.kind;
	this->collisionTree = NULL;
	this->model = (Progress *)FileGet(eFILETYPE_STAGEOBJ, g_markFileIndex, 2, g_markRecord.modelKey);
	if (this->model != NULL) {
		this->entryList = this->model->entryList;
		this->mesh = this->model->meshes;
		this->modelTextureKeys = this->model->partTextures;
		memcpy(this->textureKeys, this->modelTextureKeys, sizeof(this->textureKeys));
		this->stage1Key = this->textureKeys[1];
		this->stage0Key = this->textureKeys[2];
		this->collisionTree = NULL;
		if (g_markRecord.collisionKey != -1) {
			this->collisionTree = (CollisionTreeNode *)FileGet(eFILETYPE_STAGEOBJ, g_markFileIndex, 4, g_markRecord.collisionKey);
			if (this->collisionTree != NULL) {
				this->collisionObject = g_collisionManager.MakeObject(this->collisionTree, -1);
				this->collisionEntry.collision = this->collisionObject;
			}
			if (g_markRecord.collisionKey != -1 && this->collisionTree != NULL) {
				PushIdentityMatrix();
				SetTranslateTransformedCoord(&this->position.x);
				RotateCoord(this->angles, 0);
				g_collisionManager.PoseObject(this->collisionObject);
				g_collisionManager.PoseObject(this->collisionObject);
				PopMatrix();
				g_collisionManager.registerObjectCollisions(&this->collisionEntry);
			}
		}
		D3DVECTOR origin;
		origin.x = this->model->meshes->sphere.x;
		origin.y = this->model->meshes->sphere.y;
		origin.z = this->model->meshes->sphere.z;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&origin.x);
		SetTranslateTransformedCoord(&this->position.x);
		RotateCoord(this->angles, 0);
		TransformVertex(&origin.x, &origin.x);
		this->regionHandle = g_stageRegions.FindRegion(&origin, this->regionHandle);
		PopMatrix();
		if (this->hasMark != 0) {
			this->markTexture = g_textureSlots.CreateDepthBufferKey_MAYBE(0x100);
			new CMarkCamera(this, (eACTID)-1, (eACTFLAG)0x400001);
			MarkVertex vertices[4] = {
				{ -25.0f, 0.0f, -25.0f, 0x80FFFFFF, 0.0f, 0.0f },
				{ -25.0f, 0.0f, 25.0f, 0x80FFFFFF, 0.0f, 256.0f },
				{ 25.0f, 0.0f, -25.0f, 0x80FFFFFF, 256.0f, 0.0f },
				{ 25.0f, 0.0f, 25.0f, 0x80FFFFFF, 256.0f, 256.0f }
			};
			WORD indices[6] = { 0, 1, 2, 1, 3, 2 };
			// the last two words of the description are left unset
			MeshDescription desc;
			desc.vertices = (BYTE *)vertices;
			desc.vertexCount = 4;
			desc.flags = 0x142;
			desc.stride = 0x18;
			desc.indices = indices;
			desc.indexCount = 6;
			g_drawFactory->CreateEntryList(1, 0, &this->markEntries);
			this->markEntry = this->markEntries->MakeEntryFromMesh(0x142, &desc, 0);
		}
		if (g_markRecord.kind == 1) {
			this->boxCount = g_markRecord.boxCount;
			int index = 0;
			if (g_markRecord.boxCount > 0) {
				D3DVECTOR offset = { 0.0f, 0.0f, 0.0f };
				ColliderBox * box = &this->boxes[0];
				ColliderBoxQuery * query = &this->boxQueries[0];
				do {
					this->boxPart = (ColliderBoxPart *)FileGet(eFILETYPE_STAGEOBJ, g_markFileIndex, 7, index + g_markRecord.boxKey);
					box->parts = (ColliderBoxPart *)operator new(sizeof(ColliderBoxPart));
					box->parts->type = 3;
					box->parts->subtype = 0;
					box->partCnt = 1;
					PushIdentityMatrix();
					SetTranslateTransformedCoord(&this->position.x);
					RotateCoord(this->angles, 0);
					for (int i = 0; i < 8; i++) {
						TransformVertex(&box->parts->corners[i].x, &this->boxPart->corners[i].x);
					}
					PopMatrix();
					box->parts->centre = offset;
					query->collider = box;
					query->mask2 = 1;
					query->mask1 = 8;
					index++;
					box++;
					query++;
				} while (index < g_markRecord.boxCount);
			}
		}
	} else {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
}

// Address: 0x000BE1B0
// Status: matching
// Releases the collision object, the six boxes, the texture key and the
// vertex buffer of the mark.
CPlayerMarker::~CPlayerMarker() {
	if (this->collisionTree != NULL) {
		g_collisionManager.RemoveNode(this->collisionObject);
	}
	for (int i = 0; i < 6; i++) {
		if (this->boxes[i].parts != NULL) {
			delete this->boxes[i].parts;
		}
	}
	g_textureSlots.ReleaseTexture(this->markTexture);
	if (this->hasMark != 0) {
		this->markEntries->FreeEntry(this->markEntry);
		this->markEntries->Release();
	}
}

// Address: 0x000BE280
// Status: matching
// Looks the players up (up to four, the actions 0x2C to 0x4B) for their
// positions and distances, bobs the object, advances its phase and registers
// the collision. While the mark is shown (and fewer than three players were
// found) it also follows the camera of the first player state and the first
// player and queues the boxes.
void CPlayerMarker::Exec0Default() {
	TICK_EVERY(this);
	this->playerCount = 0;
	this->playersFound = 0;
	eACTID id = eACTID_PLAYER_MIN;
	do {
		CActBase * player = g_lpActMan->GetAction(id);
		if (player != NULL) {
			this->playerPositions[this->playerCount] = ((CPlayer *)player)->position;
			this->playersFound++;
		}
		this->playerDistances[this->playerCount] = vDist(&this->position, &this->playerPositions[this->playerCount]);
		this->playerCount++;
	} while ((UINT)this->playerCount < 4 && (id = (eACTID)(id + 1)) <= 0x4B);
	this->position.y = this->placementPtr->position.y;
	g_bobAngle += TickWhole(TickRest(this, 0), 0xB6);
	g_bobOffset = Sin(g_bobAngle) * this->bobAmplitude;
	this->position.y = g_bobOffset + this->position.y;
	float phase = this->phaseStep * g_step + this->phase;
	this->phase = phase;
	if (phase > 1.0f) {
		this->phase = phase - 1.0f;
	}
	if (this->collisionTree != NULL) {
		g_collisionManager.registerObjectCollisions(&this->collisionEntry);
	}
	if (this->hasMark != 0 && this->playersFound <= 2) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
		if (state != NULL) {
			CActBase * camera = g_lpActMan->GetAction(state->cameraActID);
			if (camera != NULL) {
				D3DVECTOR * at = (D3DVECTOR *)((CDrawBase *)camera)->cameraPosition;
				this->cameraAt.x = at->x;
				this->cameraAt.y = at->y;
				this->cameraAt.z = at->z;
			}
		}
		CActBase * player = g_lpActMan->GetAction(eACTID_PLAYER_MIN);
		if (player != NULL) {
			D3DVECTOR * at = &((CPlayer *)player)->position;
			this->markPosition.x = at->x;
			this->markPosition.y = (this->markHeight + this->position.y) + 0.2f;
			this->markPosition.z = at->z;
		}
		for (int i = 0; i < this->boxCount; i++) {
			g_collisionManager.BoxColliderBounds(&this->boxes[i]);
			g_collisionManager.addColliderBoxQuery(&this->boxQueries[i]);
		}
	}
}

// Address: 0x000BE480
// Status: matching
// Notes whether any box was touched by the stage (a result of type 0).
void CPlayerMarker::Exec1Default() {
	if (this->hasMark != 0 && this->playersFound <= 2) {
		this->boxTouched = 0;
		for (int i = 0; i < this->boxCount; i++) {
			if (this->boxQueries[i].results != NULL && this->boxQueries[i].results->otherType == 0) {
				this->boxTouched = 1;
			}
		}
	}
}

// Address: 0x000BE4E0
// Status: matching
// Each texture stage is set with the call written whole: its vtable is read ahead of the third getTexIndex, which
// keeps it across that call (in ebx for the first stage, on the stack for the second) and leaves ebx to the constant
// 1 for every TRUE, as in the original.
// Draw list: phase 7 places the object and gives the action the depth 10,
// phase 8 draws the model with alpha blending on and lighting off through
// the mesh object, then, where the boxes were touched, the mark.
void CPlayerMarker::DrawListDefault(unsigned phase) {
	switch (phase) {
	case 7:
		PushMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		RotateCoord(this->angles, 0);
		ScaleCoord(this->scale);
		StoreMatrix(this->matrix);
		PopMatrix();
		this->m_fZ = 10.0f;
		break;
	case 8:
		if (this->model != NULL) {
			BOOL blend = g_alphaBlendEnabled;
			BOOL lighting = g_lighting;
			if (g_alphaBlendEnabled != TRUE) {
				g_alphaBlendEnabled = TRUE;
				g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
			}
			if (g_lighting != FALSE) {
				g_lighting = FALSE;
				g_pMGameGLInterface->setLighting(FALSE);
			}
			if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->stage0Key)) {
				g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->stage0Key);
				g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->stage0Key));
			}
			if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
				g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
				g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
			}
			PushMatrix();
			LoadMatrix(this->matrix);
			CPixelShader * begin = g_lpMusashi->pixelShaders[10];
			if (begin->SelectPixelShader() >= 0) {
				if (this->entryList->SetTextureTransformKind(0, 7) >= 0) {
					this->entryList->SetTextureTransform(0, this->textureTransform);
					if (!(g_bumpEnvFlags & 1)) {
						g_bumpEnvFlags |= 1;
						g_bumpEnvMatrix[0] = this->bumpScaleX;
						g_bumpEnvMatrix[1] = 0.0f;
						g_bumpEnvMatrix[2] = 0.0f;
						g_bumpEnvMatrix[3] = this->bumpScaleY;
					}
					g_pMGameGLInterface->SetBumpEnvMatrix(1, (DWORD *)&g_bumpEnvMatrix[0]);
					this->entryList->DrawBufferEntry(this->mesh->entry);
					this->entryList->ResetTextureTransform(0);
					g_pMGameGLInterface->setTexCoordIndex(0, 0);
					CVertexBuffer * end = g_lpMusashi->buffer;
					end->DrawBufferPoints();
				}
			}
			begin = g_lpMusashi->pixelShaders[10];
			begin->DeselectPixelShader();
			PopMatrix();
			if (g_alphaBlendEnabled != blend) {
				g_alphaBlendEnabled = blend;
				g_pMGameGLInterface->setAlphaBlendEnabled(blend);
			}
			if (g_lighting != lighting) {
				g_lighting = lighting;
				g_pMGameGLInterface->setLighting(lighting);
			}
		}
		if (this->hasMark != 0 && this->boxTouched == 1) {
			g_pMGameGLInterface->SetAddressMode(0, FALSE);
			if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->markTexture)) {
				g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->markTexture);
				g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->markTexture));
			}
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}
			if (g_lighting != FALSE) {
				g_lighting = FALSE;
				g_pMGameGLInterface->setLighting(FALSE);
			}
			g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
			g_pMGameGLInterface->SetBlendFunc(0x302, 1);
			PushMatrix();
			SetTranslateTransformedCoord(&this->markPosition.x);
			this->markEntries->DrawBufferEntry(this->markEntry);
			PopMatrix();
			if (g_texIndexPerStage[0] != -1) {
				g_texIndexPerStage[0] = -1;
				g_pMGameGLInterface->setTextureByIndex(0, -1);
			}
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
			g_pMGameGLInterface->SetAddressMode(0, TRUE);
		}
		break;
	}
}

// Inline and defined late: the constructor above waits for it, so both scalar deleting destructors come out first.
inline CMarkCamera::CMarkCamera(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CDrawBase(lpParent, ActID, Flags) {
}

// Address: 0x000BE8F0
// Status: matching
// Empty: the vtable store and a jump to ~CActBase.
CMarkCamera::~CMarkCamera() {
}

// Address: 0x000BE900
// Status: matching
// Takes the position of the parent's mark.
void CMarkCamera::Exec1Default() {
	TICK_EVERY(this);
	CPlayerMarker * owner = (CPlayerMarker *)this->getParentAction();
	this->cameraPosition[0] = owner->markPosition.x;
	this->cameraPosition[1] = owner->markPosition.y;
	this->cameraPosition[2] = owner->markPosition.z;
	this->cameraFov = 0x71C;
}

// Address: 0x000BE930
// Status: matching
// In phase 0x13 renders the scene from above the mark into the texture of the
// parent's mark: look down on it (200 units up), draw the children.
void CMarkCamera::DrawListDefault(unsigned phase) {
	CPlayerMarker * owner = (CPlayerMarker *)this->getParentAction();
	if (phase == 0x13) {
		if (g_texIndex != g_textureSlots.getTexIndex(owner->markTexture)) {
			g_texIndex = g_textureSlots.getTexIndex(owner->markTexture);
			g_pMGameGLInterface->setRenderTargetFromArray(g_textureSlots.getTexIndex(owner->markTexture));
		}
		g_lpActMan->ClearScreen();
		g_pMGameGLInterface->SetProjection(this->cameraFov, 200.0f, 5000.0f);
		IdentityMatrix();
		RotateX(0x4000);
		SetTranslateTransformed(-this->cameraPosition[0], -this->cameraPosition[1], -this->cameraPosition[2]);
		TranslateY(200.0f);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)this->cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)this->cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
	}
}

// Address: 0x000BEA40
// Status: matching
// CPlayerMarker::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000BEA60
// Status: matching
// CMarkCamera::`scalar_deleting_destructor', generated with the vtable.

// Slots 4 to 6 and 12: folded into the identical bodies at 0x000AECC0,
// 0x000AEE80 and 0x000B3DE0. Slot 15 is the empty default.
inline void CPlayerMarker::Exec0Event() {
	this->Exec0Default();
}

inline void CPlayerMarker::Exec1Event() {
	this->Exec1Default();
}

inline void CPlayerMarker::DrawListEvent(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CPlayerMarker::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

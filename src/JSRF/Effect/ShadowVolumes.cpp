/* JSRF Decompilation: JSRF/Effect/ShadowVolumes.cpp
CPathThrower_MAYBE, CShadowVolumes, 0x000E4F10-0x000E5430.
*/

#include "../Actor/CPathThrower_MAYBE.hpp"
#include "../../MUSASHI/CQuadBatch.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x000E4F10
// Status: matching
void CPathThrower_MAYBE::Exec1Default() {
	if (!(this->flags & 0x2000)) {
		if ((UINT)this->state <= 2) {
			this->PushOutOfWalls();
			this->length = vDist(&this->probeFrom, &this->probeTo);
		}
		// the tag and the points are asked and placed once a frame, as their registries run
		if (!g_frame) {
			return;
		}
		if (g_missionGeometry->UpdateTag((UINT *)&this->tag, &this->tagGlowTo_MAYBE, &this->tagGlowFrom_MAYBE)) {
			this->flags |= 0x2000;
			this->state = 4;
			this->pointHeld = 1;
		} else {
			AddManagerPoint(this->owner->kind, &this->position);
		}
		if (this->point != -1) {
			PushMatrix();
			SetTranslateTransformedCoord(&this->position.x);
			RotateY(this->angles.y + 0x8000);
			RotateX(this->angles.x);
			RotateZ(this->angles.z);
			this->models[0]->Animate(this->pose, 0.0f);
			this->models[0]->LoadMeshMatrix(2);
			D3DVECTOR here;
			TransformVertex(&here.x, NULL);
			PopMatrix();
			g_pointRegistry.SetPointPosition(this->point, &here);
		}
	}
}

#include "../Hud/ScreenVertex.hpp"

// Address: 0x00218B70
// The four corners of the screen that the volumes darken
static ScreenVertex g_darkenScreenCorners[4] = {
	{ 0.0f, 0.0f, 0x80808060, 0, 0.0f, 0.0f },
	{ 640.0f, 0.0f, 0x80808060, 0, 1.0f, 0.0f },
	{ 0.0f, 480.0f, 0x80808060, 0, 0.0f, 1.0f },
	{ 640.0f, 480.0f, 0x80808060, 0, 1.0f, 1.0f }
};


// Address: 0x000E5030
// Status: matching
// Draw hook for the pass 10: darkens the screen with stencil volumes of the
// objects of the owner.
void CShadowVolumes::Draw(unsigned phase) {
	if (phase == 10) {
		this->buffer->SetScale(1.0f, 1.0f);
		this->buffer->AppendQuads(g_darkenScreenCorners, 1, 0);
		CPathNode * first = this->owner->first;
		CPathThrower_MAYBE * node = static_cast<CPathThrower_MAYBE *>(first);
		CActBase * player = g_lpActMan->GetAction(eACTID_PLAYER_MIN);
		BOOL blend = g_alphaBlendEnabled;
		if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(0);
		}
		if (g_alphaBlendEnabled != 1) {
			g_alphaBlendEnabled = 1;
			g_pMGameGLInterface->setAlphaBlendEnabled(1);
		}
		LightSettings light = *g_lightStack.ptrIntoArray1;
		g_lightStack.PushPart();
		g_pMGameGLInterface->setStencilEnable(1);
		g_pMGameGLInterface->SetDepthWriteEnable(0);
		while (node != NULL) {
			if ((node->flags & 0x1002000) == 0) {
				g_pMGameGLInterface->clear(2);
				g_pMGameGLInterface->SetBlendFunc(0, 1);
				g_pMGameGLInterface->SetDepthFunc(0x206);
				PushMatrix();
				LoadMatrix(node->matrix);
				ScaleZ(node->length);
				g_pMGameGLInterface->SetCullMode(2);
				g_pMGameGLInterface->setStencilSettings(0x1E02, 0x207, 1);
				node->models[3]->Draw(0, 0);
				g_pMGameGLInterface->SetCullMode(1);
				g_pMGameGLInterface->setStencilSettings(0x1E03, 0x207, 1);
				node->models[3]->Draw(0, 0);
				PopMatrix();
				if (node->state == 2) {
					TransformNormal(&light.lightDirection2.x, &node->normal.x);
					g_lightStack.SetPart(&light);
					g_lightStack.ApplyPartLights(TRUE);
					g_pMGameGLInterface->SetCullMode(2);
					g_pMGameGLInterface->setStencilSettings(0x1E02, 0x205, 0);
					player->DrawListDefault(0xF);
					g_pMGameGLInterface->SetCullMode(1);
					g_pMGameGLInterface->setStencilSettings(0x1E03, 0x205, 0);
					player->DrawListDefault(0x10);
				}
				g_pMGameGLInterface->SetDepthFunc(0x203);
				g_pMGameGLInterface->setStencilSettings(0x1E00, 0x202, 1);
				g_pMGameGLInterface->SetBlendFunc(0x302, 1);
				this->buffer->DrawQuads(1);
			}
			if (node->next == 0) {
				break;
			}
			node = static_cast<CPathThrower_MAYBE *>((CPathNode *)node->next);
		}
		g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		g_pMGameGLInterface->SetDepthWriteEnable(1);
		g_pMGameGLInterface->setStencilEnable(0);
		g_lightStack.PopPart();
		if (g_alphaBlendEnabled != blend) {
			g_alphaBlendEnabled = blend;
			g_pMGameGLInterface->setAlphaBlendEnabled(blend);
		}
	}
}

// Address: 0x000E5380
// Status: matching
CShadowVolumes::CShadowVolumes() {
	g_drawFactory->createChild(1, 0, &this->buffer);
}

// Address: 0x000E53D0
// Status: matching
CShadowVolumes::~CShadowVolumes() {
	this->buffer->ClearVertices();
	this->buffer->Release();
}

// Slot 3: folded into the thunk 0x000AEE80 (a jump to slot 2)
inline void CShadowVolumes::DrawEvent_MAYBE(unsigned phase) {
	this->Draw(phase);
}

// Address: 0x000E5430
// Status: matching
// CShadowVolumes::`scalar_deleting_destructor', generated with the vtable.

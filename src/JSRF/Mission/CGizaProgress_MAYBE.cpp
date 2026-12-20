/* JSRF Decompilation: JSRF/Mission/CGizaProgress_MAYBE.cpp
Object 0x0003D790-0x0003E41F: the Progress class
CGizaProgress_MAYBE (vtable 0x001CA490; its exception handler 0x00187188 serves the
constructor).

The vtable of CGizaProgress_MAYBE overrides slots 1 and 6 of Progress (0x0003E230 and
0x0003E3C0) and shares the others; its scalar deleting destructor is the
folded body 0x0003E210 (shared by the Progress subclasses), which
calls the thunk at 0x000425C0 (a jump to ~Progress); the vtables of the two
classes of CWeightedProgress_MAYBE point at the same body.
*/

#include "CGizaProgress_MAYBE.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../CMusashi.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Core/FRNG.hpp"

// port: the flicker is drawn, not played: in a race session its random numbers are the effects' own, not the players'
// (Effect/CParticleSystem.cpp)
FRNG & NetFxRng();
#define g_fRng NetFxRng()

void __fastcall vProd(D3DVECTOR * out, D3DVECTOR * v, float a);
void * __stdcall AllocAligned16(UINT size);
extern const DWORD g_materialTextureOps[];
extern const DWORD g_materialBlendFactors[][2];
extern const DWORD g_materialAnimPeriods[];
extern DWORD g_bigLayouts[2];
extern BOOL g_fogEnable;
extern UINT g_objectCount;
extern DWORD g_textureOps[4];

// Address: 0x0003D790
// Status: matching
CGizaProgress_MAYBE::CGizaProgress_MAYBE() {
	this->flags |= 0x200;
	this->baseAlpha_MAYBE = 0.94f;
	this->fogFade_MAYBE = 0.6f;
	this->scale = 20.0f;
	this->meshScale_MAYBE = 1.0f;
	this->tint.y = 0.0f;
	this->tint.x = 0.0f;
	this->tint.z = -1.0f;
	this->meshBlend_MAYBE = 1.0f;
	this->flicker = g_fRng.get();
	this->frame = 0;
}

// Address: 0x0003E230
// Status: matching
// Slot 1: as CWeightedProgress_MAYBE's (the whole model is one buffer for the kinds 1
// and 2), but the buffer is made by MakeWholeBuffer, from the model of the
// last node with the vertex format of the pass, and the draw flag 0x10 is
// cleared.
void CGizaProgress_MAYBE::Create(CMGameGL * gl, CDrawFactory * source, ProgressNode * nodes) {
	UINT nodeCount = 0;
	UINT modelCount = 0;
	this->CountNodes(nodes, &nodeCount, &modelCount);
	this->CollectTextures(nodes, nodeCount);
	source->CreateEntryList(modelCount, 0, &this->entryList);
	this->ReadDrawKind(nodes, nodeCount);
	if (this->drawKind == 1 || this->drawKind == 2) {
		this->secondMesh = new ProgressMesh;
		this->UnlinkLastSibling(nodes);
		nodeCount--;
		int index = 0;
		this->BuildTree(&nodes[nodeCount], &this->secondMesh, &index);
		if (this->drawKind == 1) {
			this->MakeWholeBuffer(&nodes[nodeCount], this->secondMesh);
		}
	}
	this->matrixCount = nodeCount;
	if (nodeCount > 0 && !(this->flags & 4)) {
		this->meshes = new ProgressMesh[nodeCount];
		this->matrices = (ProgressMatrix *)AllocAligned16(nodeCount * sizeof(ProgressMatrix));
		ProgressMesh * cursor = this->meshes;
		int index = 0;
		this->BuildTree(nodes, &cursor, &index);
		cursor = this->meshes;
		for (UINT i = 0; i < nodeCount; i++) {
			cursor->entry = 0;
			cursor->colouredEntry = 0;
			cursor->partCount = 0;
			cursor->parts = NULL;
			cursor++;
		}
	}
	this->flags &= ~0x10;
}

// Address: 0x0003E3C0
// Status: matching
// Slot 6: every third draw changes the flicker, then draws at the matrices
// of another Progress.
void CGizaProgress_MAYBE::DrawAt(Progress * other) {
	if (this->entryList != NULL) {
		this->frame++;
		if (this->frame >= 3) {
			this->frame = 0;
			this->flicker = g_fRng.get();
		}
		PushMatrix();
		this->DrawPartsByMaterial(other);
		PopMatrix();
	}
}

// The vertex buffer of the whole model, in the format of the pass: what
// CreateMesh is to CWeightedProgress_MAYBE. Slot 1 is its only user.
inline void CGizaProgress_MAYBE::MakeWholeBuffer(ProgressNode * node, ProgressMesh * mesh) {
	MeshDescription * model = node->model;
	mesh->entry = this->entryList->MakeEntryFromMesh(g_bigLayouts[this->shaderIndex], model, 0x100);
	mesh->colouredEntry = 0;
	this->CopyParts(node, mesh);
}

// Address: 0x0003D830
// Status: matching
// Draws each part of +0x0C through a vertex shader context of the rows at
// CMusashi 0x378 as Progress::DrawMode5 does (the pass and blend come from
// the material byte of the part's texture, with the same switch), at the
// matrices of another Progress. The constants are set once, through the first
// context that begins: the shader constants, a flicker scale from the
// camera distance and the graphics settings of the giza meshes, then the
// matrices.
void CGizaProgress_MAYBE::DrawPartsByMaterial(Progress * other) {
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	float tint[4] = { 0.0f };
	tint[0] = this->tint.x;
	tint[1] = this->tint.y;
	tint[2] = this->tint.z;
	BOOL constantsSet = FALSE;
	ProgressMeshPart * part = this->secondMesh->parts;
	CVertexShader ** contexts;
	if (this->shaderIndex == 2) {
		contexts = g_lpMusashi->bigShaders[0];
	} else if (this->shaderIndex == 3) {
		contexts = g_lpMusashi->bigShaders[1];
	} else {
		contexts = g_lpMusashi->bigShaders[this->shaderIndex];
	}
	for (UINT i = 0; i < this->secondMesh->partCount; i++, part++) {
		DWORD material[5];
		g_pMGameGLInterface->GetMaterialPart(part->texture, 0x20, material);
		BOOL stage1 = FALSE;
		UINT bits = material[1] >> 16 & 0xFF;
		UINT mode = bits & 0xF;
		UINT blend = bits >> 4 & 0xF;
		float uv[8] = {
			(float)((material[1] >> 8) & 0xF) * (1.0f / 16.0f),
			(float)((material[1] >> 12) & 0xF) * (1.0f / 16.0f),
			(float)(material[1] & 0xF) * (1.0f / 16.0f),
			(float)((material[1] >> 4) & 0xF) * (1.0f / 16.0f),
		};
		float diffuse[4];
		diffuse[0] = (float)((material[0] >> 16) & 0xFF) * (1.0f / 255.0f);
		diffuse[1] = (float)((material[0] >> 8) & 0xFF) * (1.0f / 255.0f);
		diffuse[2] = (float)(material[0] & 0xFF) * (1.0f / 255.0f);
		diffuse[3] = (float)(material[0] >> 24) * (1.0f / 255.0f);
		if (g_texIndexPerStage[0] != this->GetPartTexture(part->partTextureIndex)) {
			g_texIndexPerStage[0] = this->GetPartTexture(part->partTextureIndex);
			g_pMGameGLInterface->setTextureByIndex(0, this->GetPartTexture(part->partTextureIndex));
		}
		CVertexShader * context;
		material[1] &= 0xFFFFFF;
		if (material[1] == 0xFFFFFF || material[1] == 0xFF0000) {
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}
			context = contexts[8];
		} else {
			switch (mode & 7) {
			case 7: {
				UINT period = g_materialAnimPeriods[blend];
				UINT frame = g_lpActMan->m_dwAnimStep_MAYBE % (((material[1] & 0xFF) + 1) * period) / period;
				float step = (float)((material[1] >> 8) & 0xFF) * (1.0f / 256.0f);
				uv[3] = 1.0f;
				uv[0] = 1.0f;
				uv[2] = 0.0f;
				uv[1] = 0.0f;
				if (mode == 7) {
					uv[4] = (float)frame * step;
					uv[5] = 0.0f;
				} else {
					uv[4] = 0.0f;
					uv[5] = (float)frame * step;
				}
				context = contexts[7];
				if (g_texIndexPerStage[1] != -1) {
					g_texIndexPerStage[1] = -1;
					g_pMGameGLInterface->setTextureByIndex(1, -1);
				}
				break;
			}
			case 4:
				uv[3] += this->stage1AlphaOffset;
				g_pMGameGLInterface->SetAddressMode(1, FALSE);
				stage1 = TRUE;
			case 1:
			case 2:
			case 3:
				mode &= 7;
				if (g_textureOps[1] != g_materialTextureOps[blend]) {
					g_textureOps[1] = g_materialTextureOps[blend];
					g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
				}
				if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
					g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
					g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
				}
				context = contexts[mode];
				break;
			case 5:
				mode = 5;
				if (g_textureOps[1] != g_materialTextureOps[blend]) {
					g_textureOps[1] = g_materialTextureOps[blend];
					g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
				}
				if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
					g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
					g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
				}
				context = contexts[5];
				context->SetShaderConstant(3, NULL, 0x40);
				break;
			case 6: {
				D3DVECTOR4 axes[2];
				vProd((D3DVECTOR *)&axes[0], (D3DVECTOR *)&g_lpMusashi->billboardAxisA_MAYBE, uv[0]);
				vProd((D3DVECTOR *)&axes[1], (D3DVECTOR *)&g_lpMusashi->billboardAxisB_MAYBE, uv[2]);
				axes[0].w = uv[1];
				axes[1].w = uv[3];
				uv[0] = axes[0].x;
				uv[1] = axes[1].x;
				uv[2] = axes[0].y;
				uv[3] = axes[1].y;
				uv[4] = axes[0].z;
				uv[5] = axes[1].z;
				uv[6] = axes[0].w;
				uv[7] = axes[1].w;
				context = contexts[6];
				g_pMGameGLInterface->SetAddressMode(1, FALSE);
				stage1 = TRUE;
				if (g_textureOps[1] != g_materialTextureOps[blend]) {
					g_textureOps[1] = g_materialTextureOps[blend];
					g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
				}
				if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
					g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
					g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
				}
				mode = 6;
				break;
			}
			case 0:
				mode = 0;
				if (g_texIndexPerStage[1] != -1) {
					g_texIndexPerStage[1] = -1;
					g_pMGameGLInterface->setTextureByIndex(1, -1);
				}
				if (blend > 0) {
					g_pMGameGLInterface->SetBlendFunc(g_materialBlendFactors[blend][0], g_materialBlendFactors[blend][1]);
					if ((blend == 2 || blend == 5) && g_fogEnable != FALSE) {
						g_fogEnable = FALSE;
						g_pMGameGLInterface->setFogEnable(FALSE);
					}
				}
				context = contexts[0];
				break;
			}
		}
		if (context->SelectShader() >= 0) {
			if (!constantsSet) {
				float constants[4];
				constants[0] = 1024.0f;
				constants[1] = 1.0f;
				constants[2] = 0.0f;
				constants[3] = 0.5f;
				float scale = (this->flicker * 0.4f + 0.6f) * this->scale;
				float m[16];
				g_pMGameGLInterface->getTransform(1, (D3DMATRIX *)m, 0);
				float depth = m[11] * other->matrices[0].m[14];
				float alpha = g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_GIZA_CAMALPHA);
				float meshBA = g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_GIZA_MESH_BA);
				if (g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_DIST) > 0.5f) {
					float fog = g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_FOG);
					if (depth >= 0.0f && depth < fog) {
						meshBA += 1.0f - depth / fog;
						alpha = (depth / fog * 0.6f + 0.4f) * alpha;
					}
				}
				float values[4];
				values[0] = g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_GIZA_MESH_AP);
				values[1] = scale;
				values[2] = alpha;
				values[3] = meshBA;
				context->SetShaderConstant(0, constants, 1);
				context->SetShaderConstant(4, values, 1);
				context->SetShaderConstant(5, tint, 1);
				context->SetShaderConstant(6, NULL, 0x30);
				context->SetShaderConstant(7, NULL, 3);
				PushMatrix();
				for (UINT j = 0; j < this->matrixCount; j++) {
					LoadMatrix(other->matrices[j].m);
					context->SetShaderConstant(j * 4 + 11, NULL, 2);
				}
				PopMatrix();
				constantsSet = TRUE;
			}
			context->SetShaderConstant(1, diffuse, 1);
			context->SetShaderConstant(2, uv, 2);
			this->entryList->DrawEntryRange(this->secondMesh->entry, part->triangles, part->firstIndex);
			g_objectCount++;
			if (mode == 0 && blend > 0) {
				g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
			}
			context->ClearShaderHandle();
		}
		if (stage1) {
			g_pMGameGLInterface->SetAddressMode(1, TRUE);
		}
	}
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
}

// Address: 0x0003E210
// Status: matching
// Symbol: ??_GCGizaProgress_MAYBE@@UAEPAXI@Z
// CGizaProgress_MAYBE::`scalar deleting destructor', folded with those of the other
// Progress subclasses into this body. Its destructor call goes to the
// thunk at 0x000425C0 (a jump to ~Progress, shared by the Progress subclasses
// and kept in the object of CWeightedProgress_MAYBE): the destructor the
// compiler writes for this class is one of them.

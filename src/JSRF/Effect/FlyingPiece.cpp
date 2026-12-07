/* JSRF Decompilation: JSRF/Effect/FlyingPiece.cpp
Object 0x000EB290-0x000EB74C: the action CFlyingPiece (vtable 0x001CEED8),
derived from CActBase: one of the ten pieces that SpawnPieces throws out of a
place. It flies (state 0) with a falling height until a stage collision stops
it or 600 frames pass, waits 180 frames (state 1) and is deleted (state 2).
*/

#include <string.h>
#include "FlyingPiece.hpp"
#include "../Files/Files.hpp"
#include <math.h>
#include "../Core/TickRate.hpp"

// Address: 0x00219308
// The speed of a piece, by place (column + row * 3)
static float g_pieceSpeeds[12] = {
	2.08333325f, 4.39814806f, 4.16666651f, 2.31481481f, 4.62962961f, 4.62962961f,
	2.08333325f, 4.39814806f, 4.39814806f, 1.85185182f, 4.39814806f, 4.62962961f
};

// Address: 0x00219338
// The direction that the pieces start with, before the rotations
static D3DVECTOR g_pieceStartDirection = { 0.0f, 0.0f, 1.0f };

// Address: 0x00219344
// The rise of each of the ten pieces
static int g_pieceRises[10] = { -8192, -5825, -10012, -12743, -7281, -10922, -3640, -5461, -10558, -11832 };

// Address: 0x0021936C
// The turn of the whole fan of pieces, by place (column + row * 3)
static int g_pieceFanTurns[12] = { 0x4000, -30947, -1820, 0x8000, -14563, 0x38E3, -0x4000, 0x71C, 0x78E3, 0, 0x471C, -18204 };

// Address: 0x000EB290
// Status: matching
CFlyingPiece::CFlyingPiece(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, D3DVECTOR * position, D3DVECTOR * direction)
	: CActBase(lpParent, ActID, Flags) {
	EnemyFile * file = (EnemyFile *)FileGet(eFILETYPE_ENEMY, 0xC, 0, 0);
	this->model = file->models[3];
	this->target = *position;
	this->position = *position;
	this->direction = *direction;
	this->fall = direction->y * 2.7777777f;
	this->state = 0;
	this->counter = 0;
	this->timer = 0;
	memset(this->angles, 0, sizeof(this->angles));
	memset(&this->query, 0, sizeof(this->query));
	this->radius = 4.0f;
	this->query.mask = 0xC3F;
}

// Address: 0x000EB390
// Status: matching
void CFlyingPiece::DrawListDefault(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	RotateCoord(this->angles, 0);
	this->model->Draw(0, 0);
}

// Address: 0x000EB3C0
// Status: matching
// Puts the box of the query around the piece.
void CFlyingPiece::PutQueryBox() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->target.x);
	D3DVECTOR top;
	top.x = 0.0f;
	top.y = this->radius;
	top.z = 0.0f;
	TransformVertex(&this->corner.x, &top.x);
	g_collisionManager.makeAABB(&this->query.bounds, &this->corner, 1, this->radius);
	g_collisionManager.addQuery(&this->query, -1);
	PopMatrix();
}

// Address: 0x000EB440
// Status: matching
// When the query found something, moves the piece out of the nearest stage
// contact. Only the stage contacts are searched.
void CFlyingPiece::MoveOutOfContact() {
	if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt > 0) {
		SegmentHits hits;
		if (g_collisionManager.TraceSphere(&this->query.results, &this->corner, this->radius, &hits, 0xFFFF, -1)) {
			float nearest = 1000.0f;
			SegmentStageHit * best = NULL;
			int kind = 0;
			SegmentStageHit * hit = hits.stage;
			for (UINT n = hits.stageCnt; n > 0; n--, hit++) {
				if (hit->distance < nearest) {
					best = hit;
					nearest = hit->distance;
					kind = 1;
				}
			}
			if (kind == 1) {
				vAdd(&this->target, &best->offset);
				this->state = 1;
			} else if (kind == 2) {
				vAdd(&this->target, &((SegmentObjectHit *)best)->offset);
				this->state = 1;
			}
			g_missionPlayer->RequestSound(0x2C, 5, &this->target);
		}
	}
	this->position = this->target;
}

// Address: 0x000EB540
// Status: matching
// The place is computed in the loop (VC7 hoists it): column and row stay live
// through the loop, so the allocation temp of the new expression gets a slot of
// its own, not the dead argument slot (frame 0x14; docs/compiler.md).
void __cdecl SpawnPieces(D3DVECTOR * position, int column, int row) {
	CFlyingPiece * piece;
	CActBase * mission = g_lpActMan->GetAction(eACTID_MISSION);
	int angle = -0x1555;
	for (UINT i = 0; i < 10; i++) {
		D3DVECTOR direction;
		PushIdentityMatrix();
		RotateY(g_pieceFanTurns[column + row * 3]);
		RotateY(angle);
		RotateX(g_pieceRises[i]);
		TransformNormal(&direction.x, &g_pieceStartDirection.x);
		PopMatrix();
		piece = new CFlyingPiece(mission, (eACTID)-1, (eACTFLAG)4, position, &direction);
		piece->speed = g_pieceSpeeds[column + row * 3];
		angle += 0x444;
	}
}

// Address: 0x000EB630
// Status: matching
// The timer test is written with the common case first and the state 2 store in an else
// arm: the original gives the state 0 block its own epilogue after the state 1 block.
void CFlyingPiece::Exec0Default() {
	TICK_EVERY(this);
	switch (this->state) {
	case 2:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		return;
	case 1:
		if (g_frame && ++this->counter > 0xB4) {
			MakeMissionObject(NULL, &this->position, 1);
			g_missionPlayer->RequestSound(0x2C, 6, &this->position);
			this->state = 2;
		}
		break;
	case 0:
		if (g_frame) {
			this->timer++;
		}
		if (this->timer < 0x258) {
			this->direction.y = 0.0f;
			vMultNorm(&this->direction, &this->direction, this->speed);
			this->direction.y = this->fall;
			this->target = this->position;
			vAddProd(&this->target, &this->direction, g_step);
			if (this->fall > -2.3148148f) {
				this->fall -= 0.055555556f * g_step;
			}
			if (this->speed > 0.9259259f) {
				this->speed *= g_step == 1.0f ? 0.98f : (float)pow(0.98, (double)g_step);
			}
			this->PutQueryBox();
			this->angles[0] += TickWhole(TickRest(this, 0), 0x258);
			this->angles[1] += TickWhole(TickRest(this, 1), 0x4B0);
			this->angles[2] += TickWhole(TickRest(this, 2), 0x708);
		} else {
			this->state = 2;
		}
		break;
	}
}

// Address: 0x000EB740
// Status: matching
void CFlyingPiece::Exec1Default() {
	if (this->state == 0) {
		this->MoveOutOfContact();
	}
}

// Slots 12 and 15: bodies that the linker folded into 0x000B3DE0
inline void CFlyingPiece::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CFlyingPiece::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x002193A0
TagMarkSource g_sprayMarkMiddle = {
	{
		{ { -30.0f, -15.94448f, -34.52748f }, { 30.0f, -15.94448f, -34.52748f }, { 30.0f, -15.94448f, 5.47256f },
		  { -30.0f, -15.94448f, 5.47256f }, { 30.0f, -15.94448f, -34.52748f }, { -30.0f, 24.862598f, -34.52748f } },
		{ { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 1.0f, 0.0f, 0.0f },
		  { 0.0f, 0.0f, 1.0f }, { 0.0f, -1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } }
	},
	{ 0.00138f, 13.4682f, -9.30176f },
	{ 0.00138f, 11.369801f, -6.23484f }
};

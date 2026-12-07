// CompileFlags: /Ogityb2 /GF /GX /Gy
// Layout: stand-in (/Ob2 for this unit alone; a game project is built with one set of flags)
/* JSRF Decompilation: JSRF/Effect/ScatterEffect.cpp
Object 0x000C2420-0x000C385F: the effect class CScatterEffect_MAYBE (vtable 0x001CDCF8), the base of CScatterEffectFx_MAYBE
(CScatterEffect_MAYBE) and CScatterEffectPlain_MAYBE (CScatterEffectPlain_MAYBE). The next function, 0x000C3860, is the constructor of the action
CEffectList (CEffectList), which makes these objects from a table.

Built with /Ob2: the empty destructor is an ordinary function that the scalar deleting destructor expands and the
object still holds (0x000C2470, called by the derived classes), and the states expand StepFrame the same way.

Order. Constructor, destructor, then the draw function, the states from 2 on and the update, and behind them the
functions those call. The first pass is the constructor, the destructor and the functions at the end of the file; the vcall
thunks of the state table (0x000C2F30-0x000C2FB0, defined here with the table) close it; the scalar deleting
destructor heads the rest, which waited for the functions behind it. States 4 and 7 call nothing that the image
shows: they step the frame through an inline function defined behind them.

Data. The state table 0x00215E50 is this object's (its thunks lie in this object's code), so the sound table
0x00215E90 behind it is too, although CScatterEffectFx_MAYBE in the object before uses it as well.
*/

#include "CScatterEffect_MAYBE.hpp"
#include "../Core/DrawDistance.hpp"
#include "../Core/TickRate.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../../MUSASHI/MMath.hpp"

float __cdecl fmin(float x, float y);
float __cdecl fmax(float x, float y);

static BOOL stepToEnd(short * animation, float * frame);

// Address: 0x000C2420
// Status: matching
CScatterEffect_MAYBE::CScatterEffect_MAYBE(BYTE * record) {
	this->record = (EffectPathRecord *)record;
	this->state = 0;
	this->kind = *record;
	this->lastVariant = 0;
	this->cameraDistance = 0.0f;
	this->next = NULL;
	this->flags = 2;
	memset(&this->query, 0, sizeof(this->query));
	this->query.mask = 0xC37;
}

// Address: 0x000C2470
// Status: matching
CScatterEffect_MAYBE::~CScatterEffect_MAYBE() {
}

// Address: 0x000C2FC0
// Status: matching
// CScatterEffect_MAYBE::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000C2FE0
// Status: matching
void CScatterEffect_MAYBE::Draw() {
	SetTranslateTransformedCoord(&this->position.x);
	this->visibility = this->GetVisibility(g_playerSnapshot->sharedObjects[this->kind]);
	if (this->visibility != 0 && !(this->flags & 2)) {
		if (this->visibility == 3) {
			Progress * object = g_playerSnapshot->sharedObjects[this->kind];
			RotateY(this->heading + 0x8000);
			object->stage1AlphaOffset = this->light;
			object->alphaOverride = (400.0f * DrawScale() - this->cameraDistance) * (0.01f / DrawScale());
			object->Draw((Motion *)this->animation, this->frame);
		} else if (this->visibility != 1) {
			Progress * object = g_playerSnapshot->sharedObjects[this->kind];
			RotateY(this->heading + 0x8000);
			object->stage1AlphaOffset = this->light;
			object->alphaOverride = 1.0f;
			object->Draw((Motion *)this->animation, this->frame);
		}
	}
}

// Address: 0x000C30C0
// Status: matching
// State 3: steps the animation, round to the start at its end.
void CScatterEffect_MAYBE::State3() {
	this->StepFrame(this->animation, &this->frame);
}

// Address: 0x000C3100
// Status: matching
// State 4: steps the animation to its last frame.
void CScatterEffect_MAYBE::State4() {
	stepToEnd(this->animation, &this->frame);
}

// Address: 0x000C3140
// Status: matching
// State 5: the time to fly by variant, the sound, the box.
void CScatterEffect_MAYBE::State5() {
	this->frame = 0.0f;
	this->state = 6;
	if (this->variant == 0) {
		this->duration = 18.0f;
	} else if (this->variant == 1) {
		this->duration = 27.0f;
	} else if (this->variant == 4) {
		this->duration = 34.0f;
	} else if (this->variant == 2) {
		this->duration = 18.0f;
	}
	playSound(eSFXFILE_SE_PPLE, g_effectSounds[this->kind].soundID, &this->position);
	this->QueryCollisions();
}

// Address: 0x000C31B0
// Status: matching
// The frame is read once into a local after the step (the original keeps it in st0 for both
// variant tests), and the landing test lists the nonzero case first so its state-8 store is
// the tail shared with variant 3.
// State 6: flies on the path; at the end of the animation the object lands.
void CScatterEffect_MAYBE::State6() {
	if (!(this->flags & 1)) {
		this->state = 0;
		return;
	}
	g_missionGeometry->DirectionFromAngles(&this->angles.x, &this->direction.x);
	this->target.x = this->direction.x * this->speed * g_step + this->target.x;
	this->target.y = this->vy * g_step + this->target.y;
	this->target.z = this->direction.z * this->speed * g_step + this->target.z;
	this->StepFrame(this->animation, &this->frame);
	float frame = this->frame;
	if (this->variant == 3) {
		if (frame >= 23.0f) {
			this->speed = 0.0f;
			this->frame = 0.0f;
			this->angles.y = this->heading;
			this->animation = g_playerSnapshot->sharedAnimations[11];
			this->state = 8;
		}
	} else if (this->duration <= frame) {
		this->angles.y = this->heading;
		this->speed = 0.0f;
		this->frame = 0.0f;
		if (this->record->playOut_MAYBE != 0) {
			this->animation = g_playerSnapshot->sharedAnimations[0];
			this->state = 7;
		} else {
			this->animation = g_playerSnapshot->sharedAnimations[2];
			this->state = 8;
		}
	}
	if (this->kind == 0x2C || this->kind == 0x2D || this->kind == 0x2E || this->kind == 0x2F) {
		if (this->frame >= 17.0f) {
			this->speed = 0.0f;
			this->angles.y = this->heading;
			this->animation = g_playerSnapshot->variantAnimations[38];
			this->frame = 0.0f;
			this->state = 8;
		}
	} else if (this->kind == 0x28 || this->kind == 0x29 || this->kind == 0x2A || this->kind == 0x2B) {
		if (this->frame >= 17.0f) {
			this->speed = 0.0f;
			this->angles.y = this->heading;
			this->animation = g_playerSnapshot->variantAnimations[36];
			this->frame = 0.0f;
			this->state = 8;
		}
	}
	this->QueryCollisions();
}

// Address: 0x000C3350
// Status: matching
// State 7: plays the animation to its last frame and goes on to state 8 with another.
void CScatterEffect_MAYBE::State7() {
	if (!(this->flags & 1)) {
		this->state = 0;
		return;
	}
	if (stepToEnd(this->animation, &this->frame)) {
		return;
	}
	this->animation = g_playerSnapshot->sharedAnimations[2];
	this->frame = 0.0f;
	this->state = 8;
}

// Address: 0x000C33C0
// Status: matching
// State 8: plays the animation in a loop.
void CScatterEffect_MAYBE::State8() {
	if (!(this->flags & 1)) {
		this->state = 0;
		return;
	}
	this->StepFrame(this->animation, &this->frame);
}

// Address: 0x000C3410
// Status: matching
// The probe is declared in the block of the sweep and the heading has its own vector in the moved block:
// the two scopes are disjoint, so direction shares the probe's slot, and from (not reused for
// the heading) has as many references as to (the stack slot rules in docs/compiler.md).
// Moves the object to its next position on the ground: sweeps a segment
// through the collisions and takes the first hit that does not block.
void CScatterEffect_MAYBE::MoveOnGround() {
	D3DVECTOR from;
	D3DVECTOR to;
	if ((this->speed == 0.0f && this->vy == 0.0f) || !(this->flags & 1)) {
		return;
	}
	if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt > 0) {
		SegmentHits probe;
		from = this->position;
		from.y = from.y + 3.0f;
		to = this->target;
		to.y = to.y - 1.0f;
		if (g_collisionManager.TraceSegment(&this->query.results, &from, &to, &probe, 0xFFFF, -1)) {
			void * hit;
			if (!g_collisionManager.NearestContact(&probe, &hit)) {
				SegmentStageHit * tri = (SegmentStageHit *)hit;
				if (g_missionGeometry->IsWallFlags_MAYBE(tri->flags)) {
					this->AlignToStageHit(tri);
					SegmentStageHit * stage = probe.stage;
					for (UINT i = 0; i < probe.stageCnt; i++) {
						if (!g_missionGeometry->IsWallFlags_MAYBE(stage->flags)) {
							this->target.y = stage->point.y;
							goto moved;
						}
					}
				} else {
					this->target.x = tri->point.x;
					this->target.y = tri->point.y;
					this->target.z = tri->point.z;
					goto moved;
				}
			} else {
				SegmentObjectHit * object = (SegmentObjectHit *)hit;
				if (g_missionGeometry->IsWallFlags_MAYBE(object->tri.flags)) {
					this->AlignToObjectHit(object);
					SegmentObjectHit * objects = (&probe)->object;
					for (UINT i = 0; i < (&probe)->objectCnt; i++) {
						if (!g_missionGeometry->IsWallFlags_MAYBE(objects->tri.flags)) {
							this->target.y = objects->tri.point.y;
							goto moved;
						}
					}
				} else {
					this->target.x = object->tri.point.x;
					this->target.y = object->tri.point.y;
					this->target.z = object->tri.point.z;
					goto moved;
				}
			}
		}
	}
	if (this->vy > 0.0f) {
		this->vy = 0.0f;
	}
	this->vy = this->vy - 0.027777778f * g_step;
	if (this->vy < -0.2777778f) {
		this->vy = -0.2777778f;
	}
	goto done;
moved:
	{
		D3DVECTOR direction;
		direction.x = this->target.x - this->position.x;
		direction.y = 0.0f;
		direction.z = this->target.z - this->position.z;
		g_missionGeometry->TurnTowards(&this->angles.x, &direction, TickWhole(TickRest(this, 0), 0x38E));
		// the rise of this tick as a speed a frame
		this->vy = (this->target.y - this->position.y) / g_step;
	}
done:
	this->angles.x = 0;
	this->position = this->target;
}

// Address: 0x000C3670
// Status: matching
void CScatterEffect_MAYBE::MoveAlongPath() {
	if (this->TurnToPathPoint()) {
		UINT index = this->pathIndex;
		if (!(index < (UINT)(this->record->count - 1))) {
			this->pathStep = -1;
		} else if (index <= 0) {
			this->pathStep = 1;
		}
		this->pathIndex = this->pathStep + index;
	}
	float forward[3];
	g_missionGeometry->DirectionFromAngles(&this->angles.x, forward);
	this->target.x = forward[0] * this->speed * g_step + this->target.x;
	this->target.y = forward[1] * this->speed * g_step + this->target.y;
	this->target.z = forward[2] * this->speed * g_step + this->target.z;
}

// Address: 0x000C36F0
// Status: matching
// Once the object is neither starting nor flying: when the nearest player
// comes, picks a variant that differs from the last, the animation of it and
// the speed to fly with.
void CScatterEffect_MAYBE::TryStart() {
	int add = 0;
	if (this->state == 6) {
		this->MoveOnGround();
		return;
	}
	// whether a player sets the object off is looked at once a frame
	if (this->state > 1 && g_frame) {
		if (this->IsTriggered()) {
			this->state = 5;
			if (this->distance < 18.0f) {
				add = 2;
			}
			while (this->variant == this->lastVariant) {
				this->variant = StepRng(&g_playerSnapshot->random) % 3 + add;
			}
			this->lastVariant = this->variant;
			this->TurnToPlayerSide(g_playerSnapshot->angles[this->nearest].y);
			if (this->variant == 3) {
				this->speed = g_playerSnapshot->speeds[this->nearest] * 3.5f;
			} else if (this->variant == 4) {
				this->speed = g_playerSnapshot->speeds[this->nearest] * 3.2f;
			} else {
				this->speed = g_playerSnapshot->speeds[this->nearest] * 1.1f;
			}
			if (this->speed < 0.23148148f) {
				this->speed = 0.23148148f;
			}
			if (this->speed > 0.6944444f) {
				this->speed = 0.6944444f;
			}
		}
	}
}

// Address: 0x000C3800
// Status: matching
// State 2: moves along the path.
void CScatterEffect_MAYBE::State2() {
	this->position = this->target;
	this->MoveAlongPath();
	this->StepFrame(this->animation, &this->frame);
}

// Address: 0x000C2480
// Status: matching
// Finds the nearest player, keeps the heading (except while flying or
// vanishing) and runs the function of the state.
void CScatterEffect_MAYBE::Update() {
	this->distance = 1000.0f;
	this->nearest = 0;
	for (UINT i = 0; i < g_playerSnapshot->count; i++) {
		float distance = vDist(&this->position, &g_playerSnapshot->positions[i]);
		if (distance < this->distance) {
			this->distance = distance;
			this->nearest = i;
		}
	}
	if (this->state != 6 && this->state != 5) {
		this->heading = this->angles.y;
	}
	// The first two states set the object up and wait for it to be seen: once a frame. Bit 0x10 is cleared for the
	// draws to say anew whether the object is seen: once a frame too, as a tick's draw may be skipped.
	if (g_frame || this->state > 1) {
		(this->*g_effectStates[this->state])();
	}
	if (g_frame) {
		this->flags &= ~0x10;
	}
}

// Address: 0x000C2500
// Status: matching
void CScatterEffect_MAYBE::DrawFaded() {
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->heading + 0x8000);
	g_playerSnapshot->sharedObjects[this->kind]->alphaOverride = this->cameraDistance * 0.06666667f;
	g_playerSnapshot->sharedObjects[this->kind]->Draw((Motion *)this->animation, this->frame);
}

// Address: 0x000C2560
// Status: matching
void CScatterEffect_MAYBE::DrawShadow_MAYBE() {
	if (this->record->variant < 0x10 || this->record->variant > 0x15) {
		SetTranslateTransformedCoord(&this->position.x);
		RotateY(g_playerSnapshot->angle);
		if (this->kind < 0x28) {
			g_playerSnapshot->sharedObjects[39]->Draw(0, 0);
		} else {
			g_playerSnapshot->sharedObjects[48]->Draw(0, 0);
		}
	}
}

// Address: 0x000C25D0
// Status: matching
void CScatterEffect_MAYBE::DrawSecondPass_MAYBE() {
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->heading + 0x8000);
	g_playerSnapshot->sharedObjects[this->kind]->Animate((Motion *)this->animation, this->frame);
	g_playerSnapshot->sharedObjects[this->kind]->DrawSecondBuffer();
}

// Address: 0x000C2630
// Status: matching
// State 0: takes the first point of the path and the angles of the record, the
// speed of its variant and the animation, and starts at a random frame.
void CScatterEffect_MAYBE::State0() {
	this->position = *this->record->path;
	this->target = *this->record->path;
	this->angles = this->record->angles;
	this->speed = g_effectSpeeds[this->record->variant].speed;
	this->vy = 0.0f;
	this->flags = 2;
	this->state = 1;
	this->pathIndex = 1;
	this->pathStep = 1;
	this->animation = g_playerSnapshot->variantAnimations[this->record->variant];
	this->frame = g_playerSnapshot->random.get() * ((float)this->animation[1] - 1.0f);
	this->light = g_lightStack.LightValue(&this->position, -1);
}

// Address: 0x000C2700
// Status: matching
void CScatterEffect_MAYBE::State1() {
	if (!(this->flags & 1)) {
		this->flags &= ~2;
		if (this->record->count == 1) {
			this->state = 3;
			this->speed = 0.0f;
		} else {
			this->state = 2;
		}
	}
}

// Address: 0x000C2730
// Status: matching
// Makes the box that the object sweeps between its positions and queries the
// collisions of it; without a speed the results are cleared.
void CScatterEffect_MAYBE::QueryCollisions() {
	if ((this->speed == 0.0f && this->vy == 0.0f) || !(this->flags & 1)) {
		this->query.results.objectResultCnt = 0;
		this->query.results.stageResultCnt = 0;
		return;
	}
	D3DVECTOR from = this->position;
	from.y = from.y + 3.0f;
	D3DVECTOR to = this->target;
	to.y = to.y - 1.0f;
	this->query.bounds.min.x = fmin(from.x, to.x);
	this->query.bounds.min.y = fmin(from.y, to.y);
	this->query.bounds.min.z = fmin(from.z, to.z);
	this->query.bounds.max.x = fmax(from.x, to.x);
	this->query.bounds.max.y = fmax(from.y, to.y);
	this->query.bounds.max.z = fmax(from.z, to.z);
	g_collisionManager.addQuery(&this->query, -1);
}

// Address: 0x000C2840
// Status: matching
// Takes the place and the heading from a stage triangle that was hit: the
// object goes three times the horizontal slope on.
void CScatterEffect_MAYBE::AlignToStageHit(SegmentStageHit * hit) {
	PaddedVector forward;
	PaddedVector slope;
	PaddedVector side;
	g_missionGeometry->DirectionFromAngles(&this->angles.x, &forward.x);
	slope.x = hit->normal.x;
	slope.z = hit->normal.z;
	forward.y = 0.0f;
	slope.y = 0.0f;
	this->target.x = slope.x * 3.0f + hit->point.x;
	this->target.y = hit->point.y;
	this->target.z = slope.z * 3.0f + hit->point.z;
	vVecProd(&side, &slope, &forward);
	int angle = ATan(slope.x, slope.z);
	if (side.y > 0.0f) {
		angle -= 0x4000;
	} else {
		angle += 0x4000;
	}
	this->angles.y = angle;
}

// Address: 0x000C2900
// Status: matching
// The same for a triangle of an object.
void CScatterEffect_MAYBE::AlignToObjectHit(SegmentObjectHit * hit) {
	PaddedVector forward;
	PaddedVector slope;
	PaddedVector side;
	g_missionGeometry->DirectionFromAngles(&this->angles.x, &forward.x);
	slope.x = hit->tri.normal.x;
	slope.z = hit->tri.normal.z;
	forward.y = 0.0f;
	slope.y = 0.0f;
	this->target.x = slope.x * 3.0f + hit->tri.point.x;
	this->target.y = hit->tri.point.y;
	this->target.z = slope.z * 3.0f + hit->tri.point.z;
	vVecProd(&side, &slope, &forward);
	int angle = ATan(slope.x, slope.z);
	if (side.y > 0.0f) {
		angle -= 0x4000;
	} else {
		angle += 0x4000;
	}
	this->angles.y = angle;
}

// Address: 0x000C29C0
// Status: matching
// One result and one return: that keeps the 0 in edi for the whole function.
// How visible the object is: 0 not at all, 1 near (up to 15), 2 up to 300 and
// 3 beyond; the flags tell that it was seen.
int CScatterEffect_MAYBE::GetVisibility(Progress * object) {
	int result;
	D3DVECTOR4 sphere = object->secondMesh->sphere;
	result = 0;
	TransformVertex(&sphere.x, &sphere.x);
	float depth = FAbs(sphere.z);
	this->cameraDistance = depth;
	if (!(this->flags & 0x10)) {
		this->flags = (this->flags & ~1) | 0x10;
	}
	if (depth < 400.0f * DrawScale()) {
		if (g_pMGameGLInterface->SphereVisibility(&sphere)) {
			this->flags |= 1;
			if (this->cameraDistance <= 15.0f) {
				result = 1;
			} else {
				if (this->cameraDistance < 300.0f * DrawScale()) {
					result = 2;
				} else {
					result = 3;
				}
			}
		}
	}
	return result;
}

// Address: 0x000C2AA0
// Status: matching
BOOL CScatterEffect_MAYBE::IsTriggered() {
	float strength = g_playerSnapshot->speeds[this->nearest];
	if (strength == 0.0f) {
		return FALSE;
	}
	if (!(this->distance > 12.0f)) {
		return TRUE;
	}
	PaddedVector toObject;
	vDiff(&toObject, &this->position, &g_playerSnapshot->positions[this->nearest]);
	float length = vNormalizedEx(&toObject, &toObject);
	if (length > strength * 30.0) {
		return FALSE;
	}
	if (vDot(&toObject, (D3DVECTOR *)g_playerSnapshot->directions[this->nearest]) < 0.866f) {
		return FALSE;
	}
	vVecProd(&toObject, &toObject, (D3DVECTOR *)g_playerSnapshot->directions[this->nearest]);
	this->nearestSide = toObject.y;
	return TRUE;
}

// Address: 0x000C2B70
// Status: matching
// Turns the object to the side of the nearest player (angle + a half turn)
// and chooses the animation for its kind and variant.
void CScatterEffect_MAYBE::TurnToPlayerSide(int angle) {
	int turned = angle + 0x8000;
	if (this->nearestSide > 0.0f) {
		this->angles.y = turned + 0x4000;
		if (this->kind == 0x2C || this->kind == 0x2D || this->kind == 0x2E || this->kind == 0x2F) {
			this->animation = g_playerSnapshot->sharedAnimations[17];
		} else if (this->kind == 0x28 || this->kind == 0x29 || this->kind == 0x2A || this->kind == 0x2B) {
			this->animation = g_playerSnapshot->sharedAnimations[15];
		} else if (this->variant == 0) {
			this->animation = g_playerSnapshot->sharedAnimations[5];
		} else if (this->variant == 1) {
			this->animation = g_playerSnapshot->sharedAnimations[7];
		} else if (this->variant == 4) {
			this->animation = g_playerSnapshot->sharedAnimations[9];
		} else if (this->variant == 3) {
			int side = g_playerSnapshot->angles[this->nearest].y;
			turned = side + 0x8000;
			this->angles.y = side - 0x1555;
			this->animation = g_playerSnapshot->sharedAnimations[10];
		} else if (this->variant == 2) {
			this->animation = g_playerSnapshot->sharedAnimations[13];
		}
	} else {
		this->angles.y = turned - 0x4000;
		if (this->kind == 0x2C || this->kind == 0x2D || this->kind == 0x2E || this->kind == 0x2F) {
			this->animation = g_playerSnapshot->sharedAnimations[16];
		} else if (this->kind == 0x28 || this->kind == 0x29 || this->kind == 0x2A || this->kind == 0x2B) {
			this->animation = g_playerSnapshot->sharedAnimations[14];
		} else if (this->variant == 0) {
			this->animation = g_playerSnapshot->sharedAnimations[4];
		} else if (this->variant == 1) {
			this->animation = g_playerSnapshot->sharedAnimations[6];
		} else if (this->variant == 4) {
			this->animation = g_playerSnapshot->sharedAnimations[8];
		} else if (this->variant == 3) {
			int side = g_playerSnapshot->angles[this->nearest].y;
			turned = side + 0x8000;
			this->angles.y = side + 0x1555;
			this->animation = g_playerSnapshot->sharedAnimations[10];
		} else if (this->variant == 2) {
			this->animation = g_playerSnapshot->sharedAnimations[12];
		}
	}
	this->heading = turned;
}

// Address: 0x000C2DE0
// Status: matching
// Turns towards the next point of the path; tells whether the object is
// there (within the radius of the table). tolerance is the original's
// float read from 0x00215E7C.
BOOL CScatterEffect_MAYBE::TurnToPathPoint() {
	PaddedVector toPoint;
	D3DVECTOR cross;
	D3DVECTOR toPlayer;
	float limit = g_pathTolerance;
	vDiff(&toPoint, &this->record->path[this->pathIndex], &this->position);
	g_missionGeometry->TurnTowards(&this->angles.x, &toPoint, TickWhole(TickRest(this, 0), 0x38E));
	toPoint.y = 0.0f;
	if (this->distance < 12.0f) {
		toPlayer.x = g_playerSnapshot->positions[this->nearest].x - this->position.x;
		toPlayer.y = 0.0f;
		toPlayer.z = g_playerSnapshot->positions[this->nearest].z - this->position.z;
		if (vDot(&toPlayer, &toPoint) > 0.0f) {
			vVecProd(&cross, &toPoint, &toPlayer);
			int turn = TickWhole(TickRest(this, 1), 0x500);
			if (cross.y < 0.0f) {
				this->angles.y += turn;
			} else {
				this->angles.y -= turn;
			}
		}
	}
	if (toPoint.x * toPoint.x + toPoint.z * toPoint.z > limit * limit) {
		return FALSE;
	}
	return TRUE;
}

// Address: 0x000C2EF0
// Status: matching
void CScatterEffect_MAYBE::StepFrame(short * animation, float * frame) {
	float next = *frame + 0.5f * g_step;
	*frame = next;
	if (next >= (float)animation[1]) {
		*frame = 0.0f;
	}
}

// Steps a frame up to the last one of the animation; FALSE once it is there.
static inline BOOL stepToEnd(short * animation, float * frame) {
	if (*frame < (float)animation[1] - 1.0f) {
		*frame += 0.5f * g_step;
		return TRUE;
	}
	return FALSE;
}

// Address: 0x00215E50
EffectState g_effectStates[9] = {
	&CScatterEffect_MAYBE::State0,
	&CScatterEffect_MAYBE::State1,
	&CScatterEffect_MAYBE::State2,
	&CScatterEffect_MAYBE::State3,
	&CScatterEffect_MAYBE::State4,
	&CScatterEffect_MAYBE::State5,
	&CScatterEffect_MAYBE::State6,
	&CScatterEffect_MAYBE::State7,
	&CScatterEffect_MAYBE::State8
};

// Address: 0x00215E74
float g_effectSpeedRange_MAYBE[2] = {
	0.0f, 1.3888888f
};

// Address: 0x00215E7C
float g_pathTolerance = 10.0f;


// Address: 0x00215E80
float g_visibilityDistances_MAYBE[4] = {
	170.0f, 300.0f, 20.0f, 1.0f
};

// Address: 0x00215E90
EffectSound g_effectSounds[47] = {
	{ 0, 0, 0 },
	{ 0, 1, 0 },
	{ 0, 2, 0 },
	{ 0, 3, 0 },
	{ 0, 4, 0 },
	{ 0, 5, 0 },
	{ 0, 6, 0 },
	{ 0, 0, 0 },
	{ 0, 1, 0 },
	{ 0, 2, 0 },
	{ 0, 3, 0 },
	{ 0, 4, 0 },
	{ 0, 7, 0 },
	{ 0, 8, 0 },
	{ 0, 9, 0 },
	{ 0, 0xa, 0 },
	{ 0, 0xb, 0 },
	{ 0, 0xc, 0 },
	{ 0, 0xd, 0 },
	{ 0, 0xe, 0 },
	{ 0, 0xf, 0 },
	{ 0, 7, 0 },
	{ 0, 8, 0 },
	{ 0, 9, 0 },
	{ 0, 0xa, 0 },
	{ 0, 0xb, 0 },
	{ 0, 0xc, 0 },
	{ 0, 0xd, 0 },
	{ 0, 0xe, 0 },
	{ 0, 0xf, 0 },
	{ 0, 7, 0 },
	{ 0, 8, 0 },
	{ 0, 9, 0 },
	{ 0, 0x1f, 0 },
	{ 0, 0x1e, 0 },
	{ 0, 5, 0 },
	{ 0, 0xa, 0 },
	{ 0, 6, 0 },
	{ 0, 0xb, 0 },
	{ 0, -1, 0 },
	{ 0, -1, 0 },
	{ 0, -1, 0 },
	{ 0, -1, 0 },
	{ 0, -1, 0 },
	{ 0, -1, 0 },
	{ 0, -1, 0 },
	{ 0, -1, 0 }
};

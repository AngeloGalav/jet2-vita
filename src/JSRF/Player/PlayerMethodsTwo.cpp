/* JSRF Decompilation: JSRF/Player/PlayerMethodsTwo.cpp
The object 0x000870B0-0x0008E124: the second object of
CPlayer methods (rails, walls, items, spraying).

*/

#include <string.h>
#include "PlayerMethodsTwo.hpp"
#include "../Stage/CPointRegistry.hpp" // RegisteredPoint, PointQuery
#include "../../MUSASHI/MMath.hpp"
#include "PlayerTick.hpp"

BOOL NetGraffitiShared();   // port: Graffiti/NetGraffiti.cpp
extern "C" int HostFreeLook(void);   // port: host/window.cpp
void NetGhostRammed(int controller);   // port: Player/NetGhost.cpp

// The move of the ground under the player (triangleMove, triangleTurn) is that between an object's last two poses.
// The player's code takes it as a 60 Hz frame's, which it is for an object posed on the 60 Hz frames; an object
// posed every tick gives a tick's, made a frame's here. Which the object is shows in its poses from tick to tick:
// posed anew on two ticks running it is posed every tick; one that moves but stood since the last tick is not.
static void SurfaceMove(CPlayer * player, D3DVECTOR * a, D3DVECTOR * b) {
	if (g_playerStep == 1.0f) {
		return;
	}
	PlayerTickState * tick = PlayerTickOf(player);
	BOOL same = tick->surfaceId == player->groundObjectId;
	if (same && memcmp(a, tick->surfaceA, sizeof tick->surfaceA) == 0 && memcmp(b, tick->surfaceB, sizeof tick->surfaceB) == 0) {
		if (memcmp(a, b, sizeof tick->surfaceA) != 0) {
			tick->surfaceEveryTick = FALSE;
		}
		tick->surfacePosed = FALSE;
	} else if (same && (memcmp(a, tick->surfaceB, sizeof tick->surfaceB) == 0 || memcmp(b, tick->surfaceA, sizeof tick->surfaceA) == 0)) {
		if (tick->surfacePosed) {
			tick->surfaceEveryTick = TRUE;
		}
		tick->surfacePosed = TRUE;
	} else {
		// another triangle, or another object: nothing to tell by
		if (!same) {
			tick->surfaceEveryTick = FALSE;
		}
		tick->surfacePosed = FALSE;
	}
	tick->surfaceId = player->groundObjectId;
	memcpy(tick->surfaceA, a, sizeof tick->surfaceA);
	memcpy(tick->surfaceB, b, sizeof tick->surfaceB);
	if (tick->surfaceEveryTick) {
		player->triangleMove.x /= g_playerStep;
		player->triangleMove.y /= g_playerStep;
		player->triangleMove.z /= g_playerStep;
		player->triangleTurn = (int)(player->triangleTurn / g_playerStep);
	}
}

#define ABS(x) ((x) < 0 ? -(x) : (x))

float       __fastcall vDist(D3DVECTOR * u, D3DVECTOR * v);
void  __fastcall vSub(D3DVECTOR * u, D3DVECTOR * v);

// Address: 0x000870B0
// Status: matching
// Finds the ground below a point (from 5 above to 1 below it, in the frame
// of the angles) and keeps the point and the surface kind.
void CPlayer::FindGround(D3DVECTOR * position, int * angles) {
	float up[3];
	float down[3];
	D3DVECTOR to;
	D3DVECTOR from;
	SegmentHits probe;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&position->x);
	RotateX(angles[0]);
	RotateZ(angles[2]);
	RotateY(angles[1]);
	up[0] = 0.0f;
	up[1] = 5.0f;
	up[2] = 0.0f;
	TransformVertex(&from.x, up);
	down[0] = 0.0f;
	down[1] = -1.0f;
	down[2] = 0.0f;
	TransformVertex(&to.x, down);
	PopMatrix();
	if (g_collisionManager.TraceSegment(&this->stageQuery.results, &from, &to, &probe, 0x40, -1)) {
		void * hit;
		if (g_collisionManager.NearestContact(&probe, &hit)) {
			this->groundPoint = ((SegmentObjectHit *)hit)->tri.point;
			this->groundAttribute = ((SegmentObjectHit *)hit)->tri.attribute;
		} else {
			this->groundPoint = ((SegmentStageHit *)hit)->point;
			this->groundAttribute = ((SegmentStageHit *)hit)->attribute;
		}
		this->onGround = 1;
	}
}

// Address: 0x000871C0
// Status: matching
void CPlayer::AddStageQuery() {
	g_collisionManager.makeAABB(&this->stageQuery.bounds, &this->position, 1, this->stageQueryRadius);
	this->stageQuery.mask = 0x73FF;
	g_collisionManager.addQuery(&this->stageQuery, -1);
}

// Address: 0x00087200
// Status: matching
// Tests the segment from from to position against the stage; on a hit moves
// position to the point hit and takes the angles of the surface. The plane
// call is written in both hit branches, and the mask is a local chosen
// after the distance test (an && with the ternary in the argument list
// picks other registers).
BOOL CPlayer::HitStage(D3DVECTOR * position, int * angles, D3DVECTOR * from) {
	BOOL result = FALSE;
	SegmentHits probe;
	if (vDist(from, position) > 0.0f) {
		int mask = this->stageMaskFlag_MAYBE ? 0x3213 : 0x3293;
		if (g_collisionManager.TraceSegment(&this->stageQuery.results, from, position, &probe, mask, -1)) {
			void * hit;
			D3DVECTOR normal;
			D3DVECTOR point;
			UINT flags;
			UINT attribute;
			if (g_collisionManager.NearestContact(&probe, &hit)) {
				point = ((SegmentObjectHit *)hit)->tri.point;
				normal = ((SegmentObjectHit *)hit)->tri.normal;
				attribute = ((SegmentObjectHit *)hit)->tri.attribute;
				flags = ((SegmentObjectHit *)hit)->tri.flags;
				MakePlane((float *)&this->groundPlane, (float *)&((SegmentObjectHit *)hit)->tri.vertices[0], (float *)&((SegmentObjectHit *)hit)->tri.vertices[1], (float *)&((SegmentObjectHit *)hit)->tri.vertices[2]);
			} else {
				point = ((SegmentStageHit *)hit)->point;
				normal = ((SegmentStageHit *)hit)->normal;
				attribute = ((SegmentStageHit *)hit)->attribute;
				flags = ((SegmentStageHit *)hit)->flags;
				MakePlane((float *)&this->groundPlane, (float *)&((SegmentStageHit *)hit)->vertices[0], (float *)&((SegmentStageHit *)hit)->vertices[1], (float *)&((SegmentStageHit *)hit)->vertices[2]);
			}
			if (flags & 0x10) {
				this->slopeAngle = 0;
				this->slideSlopeAngle = this->SlopeAngle(angles[1], &normal);
				this->angleFromUp = 0;
				angles[0] = 0;
				angles[2] = 0;
			} else {
				this->slopeAngle = this->SlopeAngle(angles[1], &normal);
				this->slideSlopeAngle = 0;
				this->angleFromUp = this->AngleFromUp(&normal);
				angles[0] = this->Pitch(&normal);
				angles[2] = this->Roll(&normal);
			}
			this->downHeading = this->DownHeading(angles);
			this->surfaceFlags = flags;
			this->stageAttribute = attribute;
			*position = point;
			result = TRUE;
		}
	}
	return result;
}

// Address: 0x000873F0
// Status: matching
void CPlayer::AddGroundStageQuery_MAYBE() {
	g_collisionManager.makeAABB(&this->stageQuery.bounds, &this->position, 1, this->stageQueryRadius);
	this->stageQuery.mask = 0x73F7;
	g_collisionManager.addQuery(&this->stageQuery, -1);
}

// Address: 0x00087430
// Status: matching
// Takes the side of the stage rail ground on and its point rail flag. The
// flag is set by an if/else on bit 0 (VC7 turns it into movzx; and); a
// computed `flags & 1` or a ternary loads the byte as xor edx, edx; mov dl.
void CPlayer::TakeRailSide() {
	D3DVECTOR from;
	D3DVECTOR to;
	D3DVECTOR d;
	if (this->railForward) {
		this->PathPointIndex(&from, this->railPath->nodes, this->railSegment, this->railPath->nodeCnt);
		this->PathPointIndex(&to, this->railPath->nodes, this->railSegment - 1, this->railPath->nodeCnt);
		vDiff(&d, &to, &from);
	} else {
		this->PathPointIndex(&from, this->railPath->nodes, this->railSegment - 1, this->railPath->nodeCnt);
		this->PathPointIndex(&to, this->railPath->nodes, this->railSegment, this->railPath->nodeCnt);
		vDiff(&d, &to, &from);
	}
	int angle = ATan(d.x, d.z);
	this->railSide = AngleDiff(angle, this->angleY) < 0;
	if (this->railPath->flags & 1) {
		this->hasPointRailBonus = TRUE;
	} else {
		this->hasPointRailBonus = FALSE;
	}
	this->railFlags = this->railPath->flags;
}

// Address: 0x00087530
// Status: matching
// TakeRailSide for a rail of an object.
void CPlayer::TakeObjectRailSide() {
	D3DVECTOR from;
	D3DVECTOR to;
	D3DVECTOR d;
	if (this->railForward) {
		this->PathPointIndex(&from, this->railObjectPath->nodes[0], this->railSegment, this->railObjectPath->nodeCnt);
		this->PathPointIndex(&to, this->railObjectPath->nodes[0], this->railSegment - 1, this->railObjectPath->nodeCnt);
		vDiff(&d, &to, &from);
	} else {
		this->PathPointIndex(&from, this->railObjectPath->nodes[0], this->railSegment - 1, this->railObjectPath->nodeCnt);
		this->PathPointIndex(&to, this->railObjectPath->nodes[0], this->railSegment, this->railObjectPath->nodeCnt);
		vDiff(&d, &to, &from);
	}
	int angle = ATan(d.x, d.z);
	this->railSide = AngleDiff(angle, this->angleY) < 0;
	if (this->railObjectPath->flags & 1) {
		this->hasPointRailBonus = TRUE;
	} else {
		this->hasPointRailBonus = FALSE;
	}
	this->railFlags = this->railObjectPath->flags;
}

// Address: 0x00087630
// Status: matching
void CPlayer::AddStageQueries() {
	g_collisionManager.makeAABB(&this->stageQuery.bounds, &this->position, 1, this->stageQueryRadius);
	this->stageQuery.mask = 0x73F7;
	g_collisionManager.addQuery(&this->stageQuery, -1);
	if (this->wallQueryOn) {
		g_collisionManager.makeAABB(&this->wallQuery.bounds, &this->wallPoint, 1, this->stageQueryRadius);
		this->wallQuery.mask = 0x73F7;
		g_collisionManager.addQuery(&this->wallQuery, -1);
	}
}

// Address: 0x000876C0
// Status: matching
// Looks for a rail near the segment from from to point (on failure the
// second search uses segment, which is never set: a defect of the original).
// Takes the nearest hit: point, rail, segment and direction.
BOOL CPlayer::FindRail(D3DVECTOR * point, D3DVECTOR * from, BOOL railMode_MAYBE) {
	float forward[3];
	D3DVECTOR dir;
	GrindPathHits hits;
	D3DVECTOR segment[2] = {};   // port: never set; empty, the second search does not look from a random place
	PushIdentityMatrix();
	RotateY(this->wallHeading);
	forward[0] = 0.0f;
	forward[1] = 0.0f;
	forward[2] = 1.0f;
	if (!(this->speedForwards >= 0.0f)) {
		forward[2] = -1.0f;
	}
	TransformNormal(&dir.x, forward);
	dir.y = 0.0f;
	PopMatrix();
	UINT mask = railMode_MAYBE ? 0x37 : 0x17;
	if ((vDist(from, point) > 0.0f &&
	     g_collisionManager.FindRails(&this->stageQuery.results, from, point, this->stats->move[this->invincible].railSearchRadius, &hits, &dir, 0, mask, -1)) ||
	    (vDist(&segment[0], &segment[1]) > 0.0f &&
	     g_collisionManager.FindRails(&this->stageQuery.results, &segment[0], &segment[1], this->stats->move[this->invincible].railSearchRadius, &hits, &dir, 0, mask, -1))) {
		BOOL found = FALSE;
		float best = 100.0f;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (best > hits.stage[i].distance) {
				best = hits.stage[i].distance;
				*point = hits.stage[i].point;
				this->railPath = hits.stage[i].path;
				this->railSegment = hits.stage[i].segment;
				this->railT = hits.stage[i].t;
				if (this->speedForwards >= 0.0f) {
					this->railForward = hits.stage[i].forward;
				} else {
					this->railForward = hits.stage[i].forward == FALSE;
				}
				this->TakeRailSide();
				found = TRUE;
				this->railFound = TRUE;
			}
		}
		if (!this->ParentStateIsThree()) {
			for (i = 0; i < hits.objectCnt; i++) {
				if (best > hits.object[i].distance) {
					best = hits.object[i].distance;
					*point = hits.object[i].point;
					this->railObjectPath = hits.object[i].rail;
					this->railSegment = hits.object[i].segment;
					this->railT = hits.object[i].t;
					if (this->speedForwards >= 0.0f) {
						this->railForward = hits.object[i].forward;
					} else {
						this->railForward = hits.object[i].forward == FALSE;
					}
					this->TakeObjectRailSide();
					this->railObjectId = hits.object[i].id;
					this->railFound = FALSE;
					found = TRUE;
				}
			}
		}
		if (found) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x000879D0
// Status: matching
// FindRail for walls: takes the nearest wall near the segment.
BOOL CPlayer::FindWall(D3DVECTOR * point, D3DVECTOR * from) {
	float forward[3];
	D3DVECTOR dir;
	GrindPathHits hits;
	D3DVECTOR segment[2] = {};   // port: never set; empty, the second search does not look from a random place
	PushIdentityMatrix();
	RotateY(this->wallHeading);
	forward[0] = 0.0f;
	forward[1] = 0.0f;
	forward[2] = 1.0f;
	if (!(this->speedForwards >= 0.0f)) {
		forward[2] = -1.0f;
	}
	TransformNormal(&dir.x, forward);
	dir.y = 0.0f;
	PopMatrix();
	if ((vDist(from, point) > 0.0f &&
	     g_collisionManager.FindRails(&this->stageQuery.results, from, point, this->stats->move[this->invincible].railSearchRadius, &hits, &dir, 0, 0x2B, -1)) ||
	    (vDist(&segment[0], &segment[1]) > 0.0f &&
	     g_collisionManager.FindRails(&this->stageQuery.results, &segment[0], &segment[1], this->stats->move[this->invincible].railSearchRadius, &hits, &dir, 0, 0x2B, -1))) {
		BOOL found = FALSE;
		float best = 100.0f;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (best > hits.stage[i].distance) {
				best = hits.stage[i].distance;
				*point = hits.stage[i].point;
				this->wallPath = hits.stage[i].path;
				this->wallSegment = hits.stage[i].segment;
				this->wallT = hits.stage[i].t;
				if (this->speedForwards >= 0.0f) {
					this->wallForward = hits.stage[i].forward;
				} else {
					this->wallForward = hits.stage[i].forward == FALSE;
				}
				this->wallFound = TRUE;
				found = TRUE;
			}
		}
		if (!this->ParentStateIsThree()) {
			for (i = 0; i < hits.objectCnt; i++) {
				if (best > hits.object[i].distance) {
					best = hits.object[i].distance;
					*point = hits.object[i].point;
					this->wallObjectPath = hits.object[i].rail;
					this->wallSegment = hits.object[i].segment;
					this->wallT = hits.object[i].t;
					if (this->speedForwards >= 0.0f) {
						this->wallForward = hits.object[i].forward;
					} else {
						this->wallForward = hits.object[i].forward == FALSE;
					}
					this->wallObjectId = hits.object[i].id;
					this->wallFound = FALSE;
					found = TRUE;
				}
			}
		}
		if (found) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x00087C70
// Status: matching
// Looks for a wall along the player's side: first on the segment from from
// to the first of three points of the player file, then on the segment
// between the other two (in the direction of the first).
BOOL CPlayer::FindSideWall(D3DVECTOR * from, D3DVECTOR * point, int * angles) {
	D3DVECTOR dir;
	GrindPathHits hits;
	D3DVECTOR points[3];
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&point->x);
	TransformVertex(&points[0].x, &this->somePlayerFile1[14].x);
	TransformVertex(&points[1].x, &this->somePlayerFile1[15].x);
	TransformVertex(&points[2].x, &this->somePlayerFile1[16].x);
	PopMatrix();
	if (vDist(from, &points[0]) > 0.0f &&
	    g_collisionManager.FindRails(&this->stageQuery.results, from, &points[0], this->stats->move[this->invincible].railSearchRadius, &hits, NULL, 0, 0x23, -1)) {
		BOOL found = FALSE;
		float best = 100.0f;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (best > hits.stage[i].distance) {
				best = hits.stage[i].distance;
				*point = hits.stage[i].point;
				this->wallPath = hits.stage[i].path;
				this->wallSegment = hits.stage[i].segment;
				this->wallT = hits.stage[i].t;
				this->wallForward = hits.stage[i].forward;
				this->wallFound = TRUE;
				found = TRUE;
			}
		}
		if (!this->ParentStateIsThree()) {
			for (i = 0; i < hits.objectCnt; i++) {
				if (best > hits.object[i].distance) {
					best = hits.object[i].distance;
					*point = hits.object[i].point;
					this->wallObjectPath = hits.object[i].rail;
					this->wallSegment = hits.object[i].segment;
					this->wallT = hits.object[i].t;
					this->wallForward = hits.object[i].forward;
					this->wallObjectId = hits.object[i].id;
					this->wallFound = FALSE;
					found = TRUE;
				}
			}
		}
		if (found) {
			return TRUE;
		}
	}
	vDiff(&dir, &points[0], from);
	vNormalized(&dir, &dir);
	if (g_collisionManager.FindRails(&this->stageQuery.results, &points[1], &points[2], this->stats->move[this->invincible].railSearchRadius, &hits, &dir, 0, 0x23, -1)) {
		BOOL found = FALSE;
		float best = 100.0f;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (best > hits.stage[i].distance) {
				best = hits.stage[i].distance;
				*point = hits.stage[i].point;
				this->wallPath = hits.stage[i].path;
				this->wallSegment = hits.stage[i].segment;
				this->wallT = hits.stage[i].t;
				this->wallForward = hits.stage[i].forward;
				this->wallFound = TRUE;
				found = TRUE;
			}
		}
		if (!this->ParentStateIsThree()) {
			for (i = 0; i < hits.objectCnt; i++) {
				if (best > hits.object[i].distance) {
					best = hits.object[i].distance;
					*point = hits.object[i].point;
					this->wallObjectPath = hits.object[i].rail;
					this->wallSegment = hits.object[i].segment;
					this->wallT = hits.object[i].t;
					this->wallForward = hits.object[i].forward;
					this->wallObjectId = hits.object[i].id;
					this->wallFound = FALSE;
					found = TRUE;
				}
			}
		}
		if (found) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x00087FE0
// Status: matching
// HitStage with the mask fixed to 0x3293. The plane call is written in
// both hit branches (VC7 merges the tails after the corner addresses).
BOOL CPlayer::HitStageDefault(D3DVECTOR * position, int * angles, D3DVECTOR * from) {
	BOOL result = FALSE;
	SegmentHits probe;
	if (vDist(from, position) > 0.0f &&
	    g_collisionManager.TraceSegment(&this->stageQuery.results, from, position, &probe, 0x3293, -1)) {
		void * hit;
		D3DVECTOR normal;
		D3DVECTOR point;
		UINT flags;
		UINT attribute;
		if (g_collisionManager.NearestContact(&probe, &hit)) {
			point = ((SegmentObjectHit *)hit)->tri.point;
			normal = ((SegmentObjectHit *)hit)->tri.normal;
			attribute = ((SegmentObjectHit *)hit)->tri.attribute;
			flags = ((SegmentObjectHit *)hit)->tri.flags;
			MakePlane((float *)&this->groundPlane, (float *)&((SegmentObjectHit *)hit)->tri.vertices[0], (float *)&((SegmentObjectHit *)hit)->tri.vertices[1], (float *)&((SegmentObjectHit *)hit)->tri.vertices[2]);
		} else {
			point = ((SegmentStageHit *)hit)->point;
			normal = ((SegmentStageHit *)hit)->normal;
			attribute = ((SegmentStageHit *)hit)->attribute;
			flags = ((SegmentStageHit *)hit)->flags;
			MakePlane((float *)&this->groundPlane, (float *)&((SegmentStageHit *)hit)->vertices[0], (float *)&((SegmentStageHit *)hit)->vertices[1], (float *)&((SegmentStageHit *)hit)->vertices[2]);
		}
		if (flags & 0x10) {
			this->slopeAngle = 0;
			this->slideSlopeAngle = this->SlopeAngle(angles[1], &normal);
			this->angleFromUp = 0;
			angles[0] = 0;
			angles[2] = 0;
		} else {
			this->slopeAngle = this->SlopeAngle(angles[1], &normal);
			this->slideSlopeAngle = 0;
			this->angleFromUp = this->AngleFromUp(&normal);
			angles[0] = this->Pitch(&normal);
			angles[2] = this->Roll(&normal);
		}
		this->downHeading = this->DownHeading(angles);
		this->surfaceFlags = flags;
		this->stageAttribute = attribute;
		*position = point;
		result = TRUE;
	}
	return result;
}

// Address: 0x000881C0
// Status: matching
// Maps p from triangle a to triangle b (by its coordinates along the edges
// from the first corner, solved in the plane that keeps them apart best)
// and returns the move from p to the mapped point. When the triangle is
// degenerate in all three planes u and v are used uninitialized (a defect
// of the original).
void CPlayer::MapBetweenTriangles(D3DVECTOR * out, D3DVECTOR * a, D3DVECTOR * b, D3DVECTOR * p) {
	D3DVECTOR d;
	D3DVECTOR e1;
	D3DVECTOR e2;
	D3DVECTOR f1;
	D3DVECTOR f2;
	D3DVECTOR q;
	float det;
	float inv;
	float u = 0.0f;   // port: a triangle with no area maps to the corner
	float v = 0.0f;
	e1.x = a[1].x - a[0].x;
	e1.y = a[1].y - a[0].y;
	e1.z = a[1].z - a[0].z;
	e2.x = a[2].x - a[0].x;
	e2.y = a[2].y - a[0].y;
	e2.z = a[2].z - a[0].z;
	d.x = p->x - a[0].x;
	d.y = p->y - a[0].y;
	d.z = p->z - a[0].z;
	det = e2.z * e1.x - e2.x * e1.z;
	if (ABS(det) > 1.0f) {
		inv = 1.0f / det;
		u = (d.x * e2.z - d.z * e2.x) * inv;
		v = (d.z * e1.x - d.x * e1.z) * inv;
	} else {
		det = e2.y * e1.x - e2.x * e1.y;
		if (ABS(det) > 1.0f) {
			inv = 1.0f / det;
			u = (d.x * e2.y - d.y * e2.x) * inv;
			v = (d.y * e1.x - d.x * e1.y) * inv;
		} else {
			det = e2.z * e1.y - e2.y * e1.z;
			if (ABS(det) > 1.0f) {
				inv = 1.0f / det;
				u = (d.y * e2.z - d.z * e2.y) * inv;
				v = (d.z * e1.y - d.y * e1.z) * inv;
			}
		}
	}
	f1.x = b[1].x - b[0].x;
	f1.y = b[1].y - b[0].y;
	f1.z = b[1].z - b[0].z;
	f2.x = b[2].x - b[0].x;
	f2.y = b[2].y - b[0].y;
	f2.z = b[2].z - b[0].z;
	q.x = f1.x * u + f2.x * v + b[0].x;
	q.y = f1.y * u + f2.y * v + b[0].y;
	q.z = f1.z * u + f2.z * v + b[0].z;
	out->x = q.x - p->x;
	out->y = q.y - p->y;
	out->z = q.z - p->z;
}

// Address: 0x00088400
// Status: matching
// The turn between the (horizontal) directions of two triangles, seen in the
// frame of the angles.
int CPlayer::TriangleTurn(D3DVECTOR * a, D3DVECTOR * b, int * angles) {
	D3DVECTOR rb;
	D3DVECTOR ra;
	float da[3];
	float db[3];
	da[0] = (a[1].x - a[0].x) + (a[2].x - a[0].x);
	da[1] = (a[1].y - a[0].y) + (a[2].y - a[0].y);
	da[2] = (a[1].z - a[0].z) + (a[2].z - a[0].z);
	db[0] = (b[1].x - b[0].x) + (b[2].x - b[0].x);
	db[1] = (b[1].y - b[0].y) + (b[2].y - b[0].y);
	db[2] = (b[1].z - b[0].z) + (b[2].z - b[0].z);
	PushIdentityMatrix();
	RotateX(angles[0]);
	RotateZ(angles[2]);
	RotateY(0x8000);
	TransposeMatrix();
	TransformNormal(&ra.x, da);
	TransformNormal(&rb.x, db);
	PopMatrix();
	ra.y = 0.0f;
	rb.y = 0.0f;
	if (vNorm(&ra) > 0.001f && vNorm(&rb) > 0.001f) {
		return AngleDiff(xyToAngle(-ra.x, -ra.z), xyToAngle(-rb.x, -rb.z));
	}
	return 0;
}

// Address: 0x00088550
// Status: matching
// Removes the contacts whose normal is too short or too steep (more than 80
// degrees from up) and returns the new count. The copy moves one record
// past the end, and the record moved into place is skipped (defects of the
// original).
UINT CPlayer::DropSteepContacts(CollisionContact * contacts, UINT count) {
	D3DVECTOR up;
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;
	for (UINT i = 0; i < count; i++) {
		if (vNorm(&contacts[i].plane.normal) > 0.1f) {
			D3DVECTOR n;
			n.x = contacts[i].plane.normal.x;
			n.y = contacts[i].plane.normal.y;
			n.z = contacts[i].plane.normal.z;
			vNormalized(&n, &n);
			if (vDot(&n, &up) > 0.17365) {
				continue;
			}
		}
		for (UINT j = i; j < count; j++) {
			contacts[j] = contacts[j + 1];
		}
		count--;
	}
	return count;
}

// Address: 0x00088620
// Status: matching
// Collects the contacts of a sphere of the given radius swept from from to
// to into contacts (count used, at most 20): each touched triangle with a
// positive depth joins a contact whose plane it nearly shares (its corners
// added, the deeper depth kept) or makes a new one; object triangles are
// skipped while the parent state is 3. Then drops contacts that lie wholly
// behind another one, and of two contacts behind each other keeps the one
// with surface flag 0x100, else the one facing the sweep more (the shallower
// one when the sweep is too short). Returns the new count.
// Shape notes: the hit loops share one index i (declared in the hit block),
// the two removal passes share another, and j serves every loop; with
// per-loop indices VC7 homes them differently and keeps count in a register.
// Each removal arm ends in its own `i--; break;`. The two tie tests are
// written negated (`!(a < b)`, `!(a > b)`) because the original removes j
// exactly when the test holds and i otherwise, NaN included.
UINT CPlayer::SweepSphere(D3DVECTOR * from, D3DVECTOR * to, D3DVECTOR * ref, CollisionContact * contacts, UINT count, UINT mask, float radius) {
	SegmentHits hits;
	UINT j;
	CollisionPlane plane;
	if (g_collisionManager.TraceSweptSphere(&this->stageQuery.results, from, to, radius, &hits, mask, ref, -1)) {
		SegmentStageHit * stage = hits.stage;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (stage[i].distance > 0.0f) {
				MakePlane((float *)&plane, (float *)&stage[i].vertices[0], (float *)&stage[i].vertices[1], (float *)&stage[i].vertices[2]);
				for (j = 0; j < count; j++) {
					if (this->IsSamePlane(&contacts[j].plane, &plane, stage[i].vertices)) {
						for (UINT k = 0; k < 3; k++) {
							UINT used = contacts[j].pointCount;
							UINT m;
							for (m = 0; m < contacts[j].pointCount; m++) {
								if (contacts[j].points[m].x == stage[i].vertices[k].x &&
								    contacts[j].points[m].y == stage[i].vertices[k].y &&
								    contacts[j].points[m].z == stage[i].vertices[k].z) {
									break;
								}
							}
							if (m >= used && used < 20) {
								contacts[j].points[used] = stage[i].vertices[k];
								contacts[j].pointCount++;
							}
						}
						if (contacts[j].depth < stage[i].distance) {
							contacts[j].depth = stage[i].distance;
						}
						break;
					}
				}
				if (j == count && count < 20) {
					contacts[count].plane = plane;
					contacts[count].depth = stage[i].distance;
					contacts[count].flags = stage[i].flags;
					contacts[count].attribute = stage[i].attribute;
					contacts[count].points[0] = stage[i].vertices[0];
					contacts[count].points[1] = stage[i].vertices[1];
					contacts[count].points[2] = stage[i].vertices[2];
					contacts[count].pointCount = 3;
					contacts[count].madeBySphere = 1;
					count++;
				}
			}
		}
		if (!this->ParentStateIsThree()) {
			SegmentObjectHit * objects = hits.object;
			for (i = 0; i < hits.objectCnt; i++) {
				if (objects[i].tri.distance > 0.0f) {
					MakePlane((float *)&plane, (float *)&objects[i].tri.vertices[0], (float *)&objects[i].tri.vertices[1], (float *)&objects[i].tri.vertices[2]);
				for (j = 0; j < count; j++) {
						if (this->IsSamePlane(&contacts[j].plane, &plane, objects[i].tri.vertices)) {
							for (UINT k = 0; k < 3; k++) {
								UINT used = contacts[j].pointCount;
								UINT m;
								for (m = 0; m < contacts[j].pointCount; m++) {
									if (contacts[j].points[m].x == objects[i].tri.vertices[k].x &&
									    contacts[j].points[m].y == objects[i].tri.vertices[k].y &&
									    contacts[j].points[m].z == objects[i].tri.vertices[k].z) {
										break;
									}
								}
								if (m >= used && used < 20) {
									contacts[j].points[used] = objects[i].tri.vertices[k];
									contacts[j].pointCount++;
								}
							}
							if (contacts[j].depth < objects[i].tri.distance) {
								contacts[j].depth = objects[i].tri.distance;
							}
							break;
						}
					}
					if (j == count && count < 20) {
						contacts[count].plane = plane;
						contacts[count].depth = objects[i].tri.distance;
						contacts[count].flags = objects[i].tri.flags;
						contacts[count].attribute = objects[i].tri.attribute;
						contacts[count].points[0] = objects[i].tri.vertices[0];
						contacts[count].points[1] = objects[i].tri.vertices[1];
						contacts[count].points[2] = objects[i].tri.vertices[2];
						contacts[count].pointCount = 3;
						contacts[count].madeBySphere = 1;
						count++;
					}
				}
			}
		}
	}
	UINT i;
	for (i = 0; i < count; i++) {
		for (j = i + 1; j < count; j++) {
			if (this->AllBehindPlane(&contacts[i].plane, contacts[j].points, contacts[j].pointCount)) {
				if (!this->AllBehindPlane(&contacts[j].plane, contacts[i].points, contacts[i].pointCount)) {
					count--;
					for (UINT n = j; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
					i--;
					break;
				}
			} else if (this->AllBehindPlane(&contacts[j].plane, contacts[i].points, contacts[i].pointCount)) {
				count--;
				for (UINT n = i; n < count; n++) {
					contacts[n] = contacts[n + 1];
				}
				i--;
				break;
			}
		}
	}
	for (i = 0; i < count; i++) {
		for (j = i + 1; j < count; j++) {
			if (this->AllBehindPlane(&contacts[i].plane, contacts[j].points, contacts[j].pointCount) &&
			    this->AllBehindPlane(&contacts[j].plane, contacts[i].points, contacts[i].pointCount)) {
				if ((contacts[i].flags & 0x100) && !(contacts[j].flags & 0x100)) {
					count--;
					for (UINT n = i; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
					i--;
					break;
				} else if ((contacts[j].flags & 0x100) && !(contacts[i].flags & 0x100)) {
					count--;
					for (UINT n = j; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
					i--;
					break;
				} else {
					D3DVECTOR d;
					UINT k = j;
					vDiff(&d, to, from);
					if (vNorm(&d) < 0.005f) {
						if (!(contacts[i].depth < contacts[j].depth)) {
							k = i;
						}
					} else {
						vNormalized(&d, &d);
						float a = vDot(&d, &contacts[i].plane.normal);
						if (!(vDot(&d, &contacts[j].plane.normal) > a)) {
							k = i;
						}
					}
					count--;
					for (UINT n = k; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
				}
				i--;
				break;
			}
		}
	}
	return count;
}

// Address: 0x00088F30
// Status: matching
// SweepSphere for five spheres: sweeps each from to[n] back to from[n] and
// takes the triangles whose plane lies more than radius from to[n] (depth
// radius - distance, negative). A triangle merging into a contact adds its
// corners only while contacts[count], one past the last contact, has
// madeBySphere clear (the original tests that record, not contacts[j]); new
// contacts get madeBySphere 0. The removal passes skip the pairs made by
// SweepSphere (madeBySphere set) as in the original. Returns the new count.
// Written in the shape that matches SweepSphere (shared hit-loop and
// removal-pass indices, j for every loop, one `i--; break;` per removal arm,
// negated tie tests: the original removes j when i.depth < j.depth); with it
// count stays in its argument slot and i in ebp as in the original. The last
// pass selects a separate removal index k explicitly in both comparison
// outcomes. Initializing k to j and assigning only the i outcomes changes
// register allocation and merges different copy tails.
UINT CPlayer::SweepBody(D3DVECTOR * from, D3DVECTOR * to, CollisionContact * contacts, UINT count, UINT mask, float radius) {
	SegmentHits hits;
	UINT j;
	CollisionPlane plane;
	for (UINT n = 0; n < 5; n++) {
		if (g_collisionManager.TraceSweptSphere(&this->stageQuery.results, &to[n], &from[n], radius, &hits, mask, 0, -1)) {
			SegmentStageHit * stage = hits.stage;
			UINT i;
			for (i = 0; i < hits.stageCnt; i++) {
				MakePlane((float *)&plane, (float *)&stage[i].vertices[0], (float *)&stage[i].vertices[1], (float *)&stage[i].vertices[2]);
				float depth = radius - DistanceToPlane(NULL, (float *)&to[n], (float *)&plane);
				if (depth < 0.0f) {
					for (j = 0; j < count; j++) {
						if (this->IsSamePlane(&contacts[j].plane, &plane, stage[i].vertices)) {
							if (contacts[count].madeBySphere == 0) {
								for (UINT k = 0; k < 3; k++) {
									UINT used = contacts[j].pointCount;
									UINT m;
									for (m = 0; m < contacts[j].pointCount; m++) {
										if (contacts[j].points[m].x == stage[i].vertices[k].x &&
										    contacts[j].points[m].y == stage[i].vertices[k].y &&
										    contacts[j].points[m].z == stage[i].vertices[k].z) {
											break;
										}
									}
									if (m >= used && used < 20) {
										contacts[j].points[used] = stage[i].vertices[k];
										contacts[j].pointCount++;
									}
								}
								if (contacts[j].depth < depth) {
									contacts[j].depth = depth;
								}
							}
							break;
						}
					}
					if (j == count && count < 20) {
						contacts[count].plane = plane;
						contacts[count].depth = depth;
						contacts[count].flags = stage[i].flags;
						contacts[count].attribute = stage[i].attribute;
						contacts[count].points[0] = stage[i].vertices[0];
						contacts[count].points[1] = stage[i].vertices[1];
						contacts[count].points[2] = stage[i].vertices[2];
						contacts[count].madeBySphere = 0;
						contacts[count].pointCount = 3;
						count++;
					}
				}
			}
			if (!this->ParentStateIsThree()) {
				SegmentObjectHit * objects = hits.object;
				for (i = 0; i < hits.objectCnt; i++) {
					MakePlane((float *)&plane, (float *)&objects[i].tri.vertices[0], (float *)&objects[i].tri.vertices[1], (float *)&objects[i].tri.vertices[2]);
					float depth = radius - DistanceToPlane(NULL, (float *)&to[n], (float *)&plane);
					if (depth < 0.0f) {
						for (j = 0; j < count; j++) {
							if (this->IsSamePlane(&contacts[j].plane, &plane, objects[i].tri.vertices)) {
								if (contacts[count].madeBySphere == 0) {
									for (UINT k = 0; k < 3; k++) {
										UINT used = contacts[j].pointCount;
										UINT m;
										for (m = 0; m < contacts[j].pointCount; m++) {
											if (contacts[j].points[m].x == objects[i].tri.vertices[k].x &&
											    contacts[j].points[m].y == objects[i].tri.vertices[k].y &&
											    contacts[j].points[m].z == objects[i].tri.vertices[k].z) {
												break;
											}
										}
										if (m >= used && used < 20) {
											contacts[j].points[used] = objects[i].tri.vertices[k];
											contacts[j].pointCount++;
										}
									}
									if (contacts[j].depth < depth) {
										contacts[j].depth = depth;
									}
								}
								break;
							}
						}
						if (j == count && count < 20) {
							contacts[count].depth = depth;
							contacts[count].plane = plane;
							contacts[count].flags = objects[i].tri.flags;
							contacts[count].attribute = objects[i].tri.attribute;
							contacts[count].points[0] = objects[i].tri.vertices[0];
							contacts[count].points[1] = objects[i].tri.vertices[1];
							contacts[count].points[2] = objects[i].tri.vertices[2];
							contacts[count].madeBySphere = 0;
							contacts[count].pointCount = 3;
							count++;
						}
					}
				}
			}
		}
	}
	UINT i;
	for (i = 0; i < count; i++) {
		for (j = i + 1; j < count; j++) {
			if (contacts[i].madeBySphere != 0) {
				if (contacts[j].madeBySphere == 0 &&
				    this->AllBehindPlane(&contacts[i].plane, contacts[j].points, contacts[j].pointCount)) {
					count--;
					for (UINT n = j; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
					i--;
					break;
				}
			} else if (this->AllBehindPlane(&contacts[i].plane, contacts[j].points, contacts[j].pointCount)) {
				if (!this->AllBehindPlane(&contacts[j].plane, contacts[i].points, contacts[i].pointCount)) {
					count--;
					for (UINT n = j; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
					i--;
					break;
				}
			} else if (this->AllBehindPlane(&contacts[j].plane, contacts[i].points, contacts[i].pointCount)) {
				count--;
				for (UINT n = i; n < count; n++) {
					contacts[n] = contacts[n + 1];
				}
				i--;
				break;
			}
		}
	}
	for (i = 0; i < count; i++) {
		for (j = i + 1; j < count; j++) {
			if (contacts[i].madeBySphere == 0 &&
			    this->AllBehindPlane(&contacts[i].plane, contacts[j].points, contacts[j].pointCount)) {
				if ((contacts[i].flags & 0x100) && !(contacts[j].flags & 0x100)) {
					count--;
					for (UINT n = i; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
					i--;
					break;
				} else if ((contacts[j].flags & 0x100) && !(contacts[i].flags & 0x100)) {
					count--;
					for (UINT n = j; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
					i--;
					break;
				} else {
					D3DVECTOR d;
					UINT k;
					vDiff(&d, to, from);
					if (vNorm(&d) < 0.005f) {
						if (!(contacts[i].depth < contacts[j].depth)) {
							k = i;
						} else {
							k = j;
						}
					} else {
						vNormalized(&d, &d);
						float a = vDot(&d, &contacts[i].plane.normal);
						if (!(vDot(&d, &contacts[j].plane.normal) > a)) {
							k = i;
						} else {
							k = j;
						}
					}
					count--;
					for (UINT n = k; n < count; n++) {
						contacts[n] = contacts[n + 1];
					}
				}
				i--;
				break;
			}
		}
	}
	return count;
}

// Address: 0x00089950
// Status: matching
// The push out of the contacts (by their count), seen through the plane
// frame when one is given.
void CPlayer::PushOut(D3DVECTOR * out, CollisionContact * contacts, UINT count, CollisionPlane * plane) {
	D3DVECTOR push;
	D3DVECTOR zero;
	D3DVECTOR copy;
	D3DVECTOR b;
	D3DVECTOR a;
	switch (count) {
	case 0:
		return;
	case 1:
		this->ContactPush(&push, contacts);
		break;
	case 2:
		this->PushOut2(&push, contacts);
		break;
	case 3:
		this->PushOut3(&push, contacts);
		break;
	default:
		this->SumPushes(&push, contacts, count);
		break;
	}
	if (plane != NULL) {
		zero.x = 0.0f;
		zero.y = 0.0f;
		zero.z = 0.0f;
		copy = push;
		DistanceToPlane((float *)&a, (float *)&zero, (float *)plane);
		DistanceToPlane((float *)&b, (float *)&copy, (float *)plane);
		push.x = b.x - a.x;
		push.y = b.y - a.y;
		push.z = b.z - a.z;
	}
	*out = push;
}

// Address: 0x00089A60
// Status: matching
// Places the player's cylinder collider and queues its query.
void CPlayer::QueueCylinder() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateX(this->someAngleYZ);
	RotateZ(this->someAngleXY);
	RotateY(this->someAngleXZ + 0x8000);
	g_collisionManager.setupCylinderCollider(this->colliderCylinder1, this->colliderCylinderTemplate);
	// the others read a part's offset as a 60 Hz frame's move (how hard they are hit): a tick's move, in those units
	if (g_playerStep != 1.0f) {
		for (UINT i = 0; i < this->colliderCylinder1->partCnt; i++) {
			this->colliderCylinder1->parts[i].offset.x /= g_playerStep;
			this->colliderCylinder1->parts[i].offset.y /= g_playerStep;
			this->colliderCylinder1->parts[i].offset.z /= g_playerStep;
		}
	}
	g_collisionManager.addColliderCylinderQuery(&this->cylinderQuery);
	PopMatrix();
}

// Address: 0x00089AD0
// Status: matching
// The kind of the last stage contact of the sphere query (types 1 and 10)
// whose bit selects one: 8 gives 4, 0x10 5, 0xA 2, 0x12 3, 0xC 6, 0x14 7
// and any other bit 1; no contact gives 0.
UINT CPlayer::SphereContactKind() {
	UINT mask = 0;
	ColliderResult * contact = this->sphereQuery.results;
	if (contact != NULL) {
		do {
			if ((contact->otherType == 1 || contact->otherType == 10) && contact->otherVariant_MAYBE != 2) {
				mask = 1 << contact->bit;
			}
			contact = contact->next;
		} while (contact != NULL);
		if (mask != 0) {
			if (mask == 8) {
				return 4;
			}
			if (mask == 0x10) {
				return 5;
			}
			if (mask == 0xA) {
				return 2;
			}
			if (mask == 0x12) {
				return 3;
			}
			if (mask == 0xC) {
				return 6;
			}
			return mask == 0x14 ? 7 : 1;
		}
	}
	return 0;
}

// Address: 0x00089B50
// Status: matching
// Whether the cylinder query has a stage contact (types 1 and 10).
BOOL CPlayer::CylinderHitsStage() {
	ColliderResult * contact;
	for (contact = this->cylinderQuery.results; contact != NULL; contact = contact->next) {
		if ((contact->otherType == 1 || contact->otherType == 10) && contact->otherVariant_MAYBE != 2) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x00089B90
// Status: matching
// SphereContactKind for the contacts of type 0.
UINT CPlayer::SphereContactKind0() {
	UINT mask = 0;
	ColliderResult * contact = this->sphereQuery.results;
	if (contact != NULL) {
		do {
			if (contact->otherType == 0) {
				mask = 1 << contact->bit;
			}
			contact = contact->next;
		} while (contact != NULL);
		if (mask != 0) {
			if (mask == 8) {
				return 4;
			}
			if (mask == 0x10) {
				return 5;
			}
			if (mask == 0xA) {
				return 2;
			}
			if (mask == 0x12) {
				return 3;
			}
			if (mask == 0xC) {
				return 6;
			}
			return mask == 0x14 ? 7 : 1;
		}
	}
	return 0;
}

// Address: 0x00089C10
// Status: matching
// Queues the player's position for the tag lookup (0x2B4-0x2CF is an
// TagQuery: the position, the tag found, and the id of the player).
void CPlayer::QueueTagLookup() {
	// the tag manager takes one query a 60 Hz frame
	if (!g_playerFrame) {
		return;
	}
	this->tagQuery.position.x = this->position.x;
	this->tagQuery.position.y = this->position.y;
	this->tagQuery.position.z = this->position.z;
	this->tagQuery.ownerActID = this->m_ActID;
	g_lpTagManager.AddTagQuery(&this->tagQuery);
}

// Address: 0x00089C50
// Status: matching
// The mark of the tag the player stands in that is not his yet (a tag
// excluded from the progress has one), or -1.
int CPlayer::TagUnderPlayer(CSysTagManagerChild * tag) {
	if (tag->excludeFromTagProgress) {
		if (tag->stamina > 0.0f && someVecsDirectionCheck(&this->position, tag->marks[0].volume.points)) {
			return 0;
		}
	} else {
		for (UINT i = 0; i < tag->GMarkCnt; i++) {
			if (((tag->frontTagState >> (i * 3)) & 7) != this->controllerIndex &&
			    someVecsDirectionCheck(&this->position, tag->marks[i].volume.points)) {
				return i;
			}
		}
	}
	return -1;
}

// Address: 0x00089D10
// Status: matching
// Moves the tag on the player's back to 25 above the player. Every tick: the tag is drawn where it is put, and
// nothing here counts.
void CPlayer::PlaceBackTag() {
	float offset[3];
	D3DVECTOR point;
	if (this->hasBackTag && g_lpTagManager.FindTag(this->backTagId) != NULL) {
		if (!g_lpTagManager.IsTagActive(this->backTagId)) {
			g_lpTagManager.SetTagActive(this->backTagId, TRUE);
		}
		offset[0] = 0.0f;
		offset[1] = 25.0f;
		offset[2] = 0.0f;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		RotateX(this->angleX);
		RotateZ(this->angleZ);
		RotateY(this->angleY + 0x8000);
		g_lpTagManager.RefreshTag(this->backTagId);
		TransformVertex(&point.x, offset);
		PopMatrix();
		g_lpTagManager.SetTagPosition(this->backTagId, &point);
	}
}

// Address: 0x00089E00
// Status: matching
// Follows the graffiti stamina of the tag on the player's back.
void CPlayer::FollowTagStamina() {
	if (this->hasBackTag) {
		CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->backTagId);
		if (tag != NULL && tag->stamina > 0.0f) {
			if (this->gStamina > tag->stamina) {
				if (!this->gStaminaMax_MAYBE) {
					if (g_lpTagManager.IsTagActive(this->backTagId)) {
						this->PlayReactionVoice1();
					}
					this->gStaminaMax_MAYBE = 1;
				}
			} else {
				this->gStaminaMax_MAYBE = 0;
			}
			this->gStamina = tag->stamina;
		}
	}
}

// Address: 0x00089EB0
// Status: matching
// The spray animation for a target point: by its height and distance in the
// player's frame (low and near, high and near, or else by its side) and by
// its angle; 0xF0 is the default. mirrored selects the second table.
int CPlayer::SprayAnimation(D3DVECTOR * target) {
	D3DVECTOR local;
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY + 0x8000);
	InverseMatrix();
	TransformVertex(&local.x, &target->x);
	PopMatrix();
	int angle = xyToAngle(-local.x, -local.z);
	float distance = FSqrt(local.z * local.z + local.x * local.x);
	if (this->mirrored) {
		if (local.y < 5.0f && distance < 20.0f) {
			if (angle > 0x4000 && distance > 5.0f) {
				return 0xF0;
			}
			if (angle < -0x4000 && distance > 5.0f) {
				return 0xF0;
			}
			return 0xF1;
		}
		if (local.y > 20.0f && distance < 20.0f) {
			if (angle > 0x4000 && distance > 5.0f) {
				return 0xF0;
			}
			if (angle < -0x4000 && distance > 5.0f) {
				return 0xF0;
			}
			return 0xF2;
		}
		if (angle > 0x5555) {
			return 0xF0;
		}
		if (angle < -0x5555) {
			return 0xF0;
		}
		if (angle > 0x2AAA) {
			return 0xF5;
		}
		if (angle < -0x2AAA) {
			return 0xF6;
		}
		return angle < 0 ? 0xF4 : 0xF3;
	}
	if (local.y < 5.0f && distance < 20.0f) {
		if (angle > 0x4000 && distance > 5.0f) {
			return 0xF4;
		}
		if (angle < -0x4000 && distance > 5.0f) {
			return 0xF3;
		}
		return 0xF1;
	}
	if (local.y > 20.0f && distance < 20.0f) {
		if (angle > 0x4000 && distance > 5.0f) {
			return 0xF4;
		}
		if (angle < -0x4000 && distance > 5.0f) {
			return 0xF3;
		}
		return 0xF2;
	}
	if (angle > 0x2AAA) {
		return angle > 0x5555 ? 0xF4 : 0xF6;
	}
	if (angle < -0x2AAA) {
		return angle < -0x5555 ? 0xF3 : 0xF5;
	}
	return 0xF0;
}

// Address: 0x0008A1A0
// Status: matching
// Reports a paint event at a point to the mission manager child 0xE8.
void CPlayer::ReportPaint(D3DVECTOR * position) {
	CEffectManager * child = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (child != NULL) {
		child->CreateEffect(0xC, position, NULL);
	}
}

// Address: 0x0008A1D0
// Status: matching
// Turns the heading to run along the tag being sprayed when the player's
// vertical plane through its normal crosses the tag outline (an edge, or the
// first or last edge on the right side); returns the new heading, or yaw.
// The two points of the plane and the edge with the offset
// of the hit from its start are arrays: as separate vectors VC7 orders their
// stack slots by use (the copied point lowest, the side point above line),
// the arrays keep the original's slots. Each found path computes the angle
// itself and sets found, which the compiler threads into jumps to the shared
// block.
int CPlayer::FollowTagOutline(int yaw) {
	D3DVECTOR up;
	D3DVECTOR hit;
	D3DVECTOR planePoint[2];
	D3DVECTOR edge[2];
	D3DVECTOR normal;
	SegmentRecord line;
	CollisionPlane plane;
	int angle;
	BOOL found = FALSE;
	if (this->tagOutline != NULL) {
		up.x = 0.0f;
		up.y = 1.0f;
		up.z = 0.0f;
		if (vNorm(&this->tagOutline->normal) < 0.5f) {
			return yaw;
		}
		vNormalized(&normal, &this->tagOutline->normal);
		if (ABS(vDot(&normal, &up)) > 0.95f) {
			return yaw;
		}
		vSum(&planePoint[0], &this->position, &this->tagOutline->normal);
		vCopy(&planePoint[1], &this->position);
		planePoint[1].y += 50.0f;
		MakePlane((float *)&plane, (float *)&this->position, (float *)&planePoint[0], (float *)&planePoint[1]);
		for (UINT i = 0; i < 4; i++) {
			MakeSegment((float *)&line, (float *)&this->tagOutline->points[i], (float *)&this->tagOutline->points[i + 1]);
			if (IntersectLinePlane((float *)&hit, (float *)&line, (float *)&plane) && IsPointBetween((float *)&line, (float *)&hit)) {
				angle = ATan(line.direction.x, line.direction.z);
				found = TRUE;
				break;
			}
		}
		if (!found) {
			MakeLine((float *)&line, (float *)&this->tagOutline->points[1], (float *)&this->tagOutline->points[0]);
			if (IntersectLinePlane((float *)&hit, (float *)&line, (float *)&plane)) {
				vDiff(&edge[0], &this->tagOutline->points[0], &this->tagOutline->points[1]);
				vDiff(&edge[1], &hit, &this->tagOutline->points[1]);
				if (vDot(&edge[0], &edge[1]) > 0.0f) {
					angle = ATan(line.direction.x, line.direction.z);
					found = TRUE;
				}
			}
		}
		if (!found) {
			MakeLine((float *)&line, (float *)&this->tagOutline->points[3], (float *)&this->tagOutline->points[4]);
			if (IntersectLinePlane((float *)&hit, (float *)&line, (float *)&plane)) {
				vDiff(&edge[0], &this->tagOutline->points[4], &this->tagOutline->points[3]);
				vDiff(&edge[1], &hit, &this->tagOutline->points[3]);
				if (vDot(&edge[0], &edge[1]) > 0.0f) {
					angle = ATan(line.direction.x, line.direction.z);
					found = TRUE;
				}
			}
		}
		if (found) {
			if (ABS(AngleDiff(yaw, angle)) >= 0x4000) {
				angle += 0x8000;
			}
			((CPlayerInput *)this->getParentAction())->latestStickAngle = angle;
			return angle;
		}
	}
	return yaw;
}

// Address: 0x0008A4A0
// Status: matching
// Updates the talk trigger at the player (0x2E8, an TalkTrigger whose
// bounds start with the position) and tests it against the talk
// characters; cleared when the player cannot talk.
void CPlayer::UpdateTalkTrigger(int talkFlag_MAYBE) {
	// the talk registry takes one trigger a 60 Hz frame, with a press of any tick of it
	if (!g_playerFrame) {
		return;
	}
	BOOL everyTick = g_playerEveryTick;
	g_playerEveryTick = FALSE;
	UINT mask = this->getInputMask_MAYBE();
	g_playerEveryTick = everyTick;
	if (this->movementStateInSomeRange()) {
		this->talkTrigger.position.x = this->position.x;
		this->talkTrigger.position.y = this->position.y;
		this->talkTrigger.position.z = this->position.z;
		if (mask & 0x40000) {
			g_talkRegistry.AddTalkTrigger(&this->talkTrigger, 1, this->talking, talkFlag_MAYBE, this->talkCharacter);
		} else {
			g_talkRegistry.AddTalkTrigger(&this->talkTrigger, 0, this->talking, talkFlag_MAYBE, this->talkCharacter);
		}
	} else {
		memset(&this->talkTrigger, 0, sizeof(this->talkTrigger));
	}
}

void NetGhostBody(CPlayer * player, int kind);   // NetGhost.cpp
BOOL NetRaceApart();   // Mission/NetRace.cpp

// Address: 0x0008A530
// Status: matching
// Sets up the player's sphere query: the id of each part (player, controller
// and state), and what the player can pick up.
void CPlayer::SetupSphereQuery() {
	UINT id;
	if (this->MoveStateInSomeRange()) {
		id = ((this->team << 8 | this->controllerIndex) << 16) | 0x100;
	} else if (this->invincible) {
		id = ((this->team << 8 | this->controllerIndex) << 16) | 0x200;
	} else if (this->boostTimer > 0) {
		id = ((this->team << 8 | this->controllerIndex) << 16) | 0x300;
	} else {
		id = (this->team << 8 | this->controllerIndex) << 16;
	}
	this->sphereQuery.mask1 = 1;
	for (UINT i = 0; i < this->colliderSphere1->partCnt; i++) {
		this->colliderSphere1->parts[i].type = 0;
		this->colliderSphere1->parts[i].subtype = g_sphereColliderPartIds[i] | id;
	}
	this->sphereQuery.mask2 = 0x17F3;
	if (!this->StateInSomeRange()) {
		this->sphereQuery.mask1 |= 0x820000;
		this->sphereQuery.mask2 |= 0x1040000;
	}
	if (this->cans < this->cansMax) {
		this->sphereQuery.mask1 |= 0x2000;
		this->sphereQuery.mask2 |= 0x4000;
	}
	if (this->stamina < this->staminaMax) {
		this->sphereQuery.mask1 |= 0x8000;
		this->sphereQuery.mask2 |= 0x10000;
	}
	if (this->heldItem < ITEM_BOOSTDASH && this->heldItem != ITEM_BALL) {
		this->sphereQuery.mask1 |= 0x80000;
		this->sphereQuery.mask2 |= 0x100000;
	}
	this->sphereQuery.mask1 |= 0x200000;
	this->sphereQuery.mask2 |= 0x400000;
	// port: on the line of a race of the online world and for its first five seconds nobody meets another's body
	// (the racers begin one inside another): this one looks for none
	if (NetRaceApart()) this->sphereQuery.mask2 &= ~1u;
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateX(this->someAngleYZ);
	RotateZ(this->someAngleXY);
	RotateY(this->someAngleXZ);
	g_collisionManager.setupSphereCollider(this->colliderSphere1, this->colliderSphereTemplate);
	// the others read a part's offset as a 60 Hz frame's move (a barrel is knocked over above 0.5, a player rammed
	// above 0.69): a tick's move, in those units
	if (g_playerStep != 1.0f) {
		for (UINT i = 0; i < this->colliderSphere1->partCnt; i++) {
			this->colliderSphere1->parts[i].offset.x /= g_playerStep;
			this->colliderSphere1->parts[i].offset.y /= g_playerStep;
			this->colliderSphere1->parts[i].offset.z /= g_playerStep;
		}
	}
	g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
	PopMatrix();
	NetGhostBody(this, (int)(id >> 8 & 3));   // the other players of a network game meet this body too
}

// Address: 0x0008A730
// Status: matching
// Quality: stand-in (a goto past the switch that only shapes the code)
// The animation for a contact with an object (kinds 1 and 2) or the stage
// (3 and 4), by the contact's bit and side; also turns contactAngle to face it.
// Any other contact returns an uninitialized result (a defect of the
// original: the value is that of the argument's stack slot).
// Stage case 1 leaves both switches through the common return. A break or
// a direct return instead changes tail merging and the result's scheduling:
// the original clears ebx between the argument pushes and the angle call.
int CPlayer::ContactAnimation(ColliderResult * contact) {
	float forward[3];
	D3DVECTOR dir;
	int result;
	PushIdentityMatrix();
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	forward[0] = 0.0f;
	forward[1] = 0.0f;
	forward[2] = 1.0f;
	TransformNormal(&dir.x, forward);
	PopMatrix();
	switch (contact->kind) {
	case 1:
		switch (contact->bit) {
		case 1:
			result = 0;
			this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
			break;
		case 2:
			result = 6;
			this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
			break;
		case 3:
			if (vDot(&dir, &contact->normal) < 0.0f) {
				result = 7;
				this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
			} else {
				result = 1;
				this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
			}
			break;
		case 4:
			if (vDot(&dir, &contact->normal) < 0.0f) {
				result = 8;
				this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
			} else {
				result = 2;
				this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
			}
			break;
		}
		break;
	case 2:
		switch (contact->bit) {
		case 1:
			result = 3;
			this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
			break;
		case 2:
			result = 9;
			this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
			break;
		case 3:
			if (vDot(&dir, &contact->normal) < 0.0f) {
				result = 10;
				this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
			} else {
				result = 4;
				this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
			}
			break;
		case 4:
			if (vDot(&dir, &contact->normal) < 0.0f) {
				result = 11;
				this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
			} else {
				result = 5;
				this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
			}
			break;
		}
		break;
	case 3:
	case 4:
		if (vDot(&dir, &contact->otherOffset) < 0.0f) {
			switch (contact->bit) {
			case 1:
				result = 0;
				this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
				goto done;
			case 2:
				result = 6;
				this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
				break;
			case 3:
				result = 1;
				this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
				break;
			case 4:
				result = 2;
				this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
				break;
			}
		} else {
			switch (contact->bit) {
			case 1:
				result = 3;
				this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
				break;
			case 2:
				result = 9;
				this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
				break;
			case 3:
				result = 4;
				this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
				break;
			case 4:
				result = 5;
				this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
				break;
			}
		}
		break;
	}
done:
	return result;
}

// Address: 0x0008ABE0
// Status: matching
// ContactAnimation for a contact met while flying: by the side the player faces
// and the side of its normal. Other bits return an uninitialized result (a
// defect of the original). The facing branch has the xyToAngle call after
// each inner switch (VC7 then gives each switch its own default block); the
// other branch has it once after the if/else, as the original merges it.
int CPlayer::FlyingContactAnimation(ColliderResult * contact) {
	float forward[3];
	D3DVECTOR dir;
	int result;
	PushIdentityMatrix();
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	forward[0] = 0.0f;
	forward[1] = 0.0f;
	forward[2] = 1.0f;
	TransformNormal(&dir.x, forward);
	PopMatrix();
	if (vDot(&contact->normal, &dir) >= 0.0f) {
		if (vDot(&contact->selfOffset, &contact->otherOffset) <= 0.0f) {
			switch (contact->bit) {
			case 1:
			case 2:
				result = 0;
				break;
			case 3:
				result = 1;
				break;
			case 4:
				result = 2;
				break;
			}
			this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
		} else {
			switch (contact->bit) {
			case 1:
			case 2:
				result = 3;
				break;
			case 3:
				result = 4;
				break;
			case 4:
				result = 5;
				break;
			}
			this->contactAngle = xyToAngle(contact->normal.x, contact->normal.z);
		}
	} else {
		if (vDot(&contact->selfOffset, &contact->otherOffset) <= 0.0f) {
			switch (contact->bit) {
			case 1:
			case 2:
				result = 6;
				break;
			case 3:
				result = 7;
				break;
			case 4:
				result = 8;
				break;
			}
		} else {
			switch (contact->bit) {
			case 1:
			case 2:
				result = 9;
				break;
			case 3:
				result = 10;
				break;
			case 4:
				result = 11;
				break;
			}
		}
		this->contactAngle = xyToAngle(-contact->normal.x, -contact->normal.z);
	}
	return result;
}

BOOL NetSessionPlayer(const CPlayer * player);   // port: Player/NetGhost.cpp, a race session's racer

// Address: 0x0008AE00
// Status: matching
// Draws the item of a vs. pickup: weights by the player's level (rank,
// 1 to 4) from the vs. settings, the second table for a player without a
// camera; ITEM_INVINCIBILITY when they are all zero.
int CPlayer::rollVsItem() {
	MissionStats weights;
	int level = this->rank - 1;
	if (level < 0) {
		level = 0;
	} else if (level > 3) {
		level = 3;
	}
	FillPauseSummary(&weights);
	// port: a race session's racer (Player/NetGhost.cpp) has a camera in its own machine's game and none in the
	// others', and is the same player in each: the weights of a player with one
	UINT * table = this->cameraActID < 0 && !NetSessionPlayer(this) ? weights.itemWeightsWithoutCamera[level] : weights.itemWeightsWithCamera[level];
	UINT total = table[0] + table[1] + table[2] + table[3] + table[4] + table[5] + table[6] + table[7];
	if (total != 0) {
		UINT roll = this->playerRNG(total);
		for (UINT i = 0; i < 8; i++) {
			if (roll < table[i]) {
				return vsItems_MAYBE[i];
			}
			roll -= table[i];
		}
	}
	return ITEM_INVINCIBILITY;
}

// Address: 0x0008AEB0
// Status: matching
// Registers the lock-on query (0x328-0x393, a PointQuery of
// g_pointRegistry): from the camera along its view, or from above the
// player along his heading when he has no camera. The statement order of the
// branch without a camera sets both the order of the hoisted loads and of
// the stores.
void CPlayer::QueueLockOn() {
	D3DVECTOR dir;
	CPlayerInput * state = (CPlayerInput *)this->getParentAction();
	if (state->cutsceneActive_MAYBE == 0) {
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
		// port: a race session's racer (Player/NetGhost.cpp) locks on the same in every machine's game, its own with
		// its camera and the others' without: from above the player along the way they face, as a player with no
		// camera, to what a player with one may lock on to (the players only with the cans of a boost, or a bomb)
		if (NetSessionPlayer(this)) {
			this->lockOnQuery.position = this->position;
			this->lockOnQuery.segmentStart = this->position;
			this->lockOnQuery.position.y += 12.0f;
			dir.x = 0.0f;
			dir.y = 0.0f;
			dir.z = 1.0f;
			PushIdentityMatrix();
			RotateY(this->angleY);
			TransformNormal(&this->lockOnQuery.direction.x, &dir.x);
			TransformNormal(&this->lockOnQuery.segmentEnd.x, &dir.x);
			PopMatrix();
			this->lockOnQuery.maxDistance[1] = this->lockOnQuery.maxDistance[0] = 350.0f;
			this->lockOnQuery.heightBelow = this->lockOnQuery.heightAbove = 80.0f;
			this->lockOnQuery.chained_MAYBE = this->lockedOn_MAYBE;
			this->lockOnQuery.angle = 0x3555;
			this->lockOnQuery.minDistance = 0;
			this->lockOnQuery.value = this->cameraActID;
			this->lockOnQuery.excludeOwner = this->m_ActID;
			this->lockOnQuery.queryTeam = this->team;
			this->lockOnQuery.typeMask = 6;
			this->lockOnQuery.teamMode_MAYBE = 0;
			switch (this->heldItem) {
			case ITEM_BOMB1:
			case ITEM_BOMB2:
			case ITEM_BOMB3:
				this->lockOnQuery.typeMask = 7;
				break;
			case ITEM_BALL:
				this->lockOnQuery.teamMode_MAYBE = 1;
				this->lockOnQuery.typeMask = 7;
				break;
			default:
				if (this->cansGreaterOrEqual(this->stats->cansToBoost)) {
					this->lockOnQuery.typeMask |= 1;
				}
				break;
			}
			g_pointRegistry.AddQuery(&this->lockOnQuery);
		} else if (camera != NULL) {
			this->lockOnQuery.position = camera->trackingCameraPos;
			dir.x = camera->fpCameraPos.x - camera->trackingCameraPos.x;
			dir.y = camera->fpCameraPos.y - camera->trackingCameraPos.y;
			dir.z = camera->fpCameraPos.z - camera->trackingCameraPos.z;
			// port: with free look the eye is where the player turned it, not where the game's camera would have it,
			// and what one locks on to is what one looks at: the view as it is drawn (its eye and its target)
			if (HostFreeLook()) {
				this->lockOnQuery.position.x = camera->cameraPosition[0], this->lockOnQuery.position.y = camera->cameraPosition[1], this->lockOnQuery.position.z = camera->cameraPosition[2];
				dir.x = camera->cameraTarget[0] - camera->cameraPosition[0];
				dir.y = camera->cameraTarget[1] - camera->cameraPosition[1];
				dir.z = camera->cameraTarget[2] - camera->cameraPosition[2];
			}
			vNormalized(&dir, &dir);
			this->lockOnQuery.direction = dir;
			this->lockOnQuery.angle = camera->finalFov;
			this->lockOnQuery.maxDistance[1] = this->lockOnQuery.maxDistance[0] = 350.0f;
			this->lockOnQuery.heightBelow = this->lockOnQuery.heightAbove = 80.0f;
			this->lockOnQuery.chained_MAYBE = this->lockedOn_MAYBE;
			this->lockOnQuery.minDistance = 0;
			this->lockOnQuery.segmentStart = this->position;
			dir.x = 0.0f;
			dir.y = 0.0f;
			dir.z = 1.0f;
			PushIdentityMatrix();
			RotateY(this->angleY);
			TransformNormal(&this->lockOnQuery.segmentEnd.x, &dir.x);
			PopMatrix();
			this->lockOnQuery.value = this->cameraActID;
			this->lockOnQuery.excludeOwner = this->m_ActID;
			this->lockOnQuery.queryTeam = this->team;
			this->lockOnQuery.typeMask = 6;
			switch (this->heldItem) {
			case ITEM_BOMB1:
			case ITEM_BOMB2:
			case ITEM_BOMB3:
				this->lockOnQuery.typeMask = 7;
				this->lockOnQuery.teamMode_MAYBE = 0;
				break;
			case ITEM_BALL:
				this->lockOnQuery.teamMode_MAYBE = 1;
				this->lockOnQuery.typeMask = 7;
				break;
			default:
				if (this->cansGreaterOrEqual(this->stats->cansToBoost)) {
					this->lockOnQuery.typeMask |= 1;
					this->lockOnQuery.teamMode_MAYBE = 0;
				}
				break;
			}
			g_pointRegistry.AddQuery(&this->lockOnQuery);
		} else {
			this->lockOnQuery.position = this->position;
			this->lockOnQuery.segmentStart = this->position;
			this->lockOnQuery.position.y += 12.0f;
			dir.x = 0.0f;
			dir.y = 0.0f;
			dir.z = 1.0f;
			PushIdentityMatrix();
			RotateY(this->angleY);
			TransformNormal(&this->lockOnQuery.direction.x, &dir.x);
			TransformNormal(&this->lockOnQuery.segmentEnd.x, &dir.x);
			PopMatrix();
			this->lockOnQuery.maxDistance[1] = this->lockOnQuery.maxDistance[0] = 350.0f;
			this->lockOnQuery.heightBelow = this->lockOnQuery.heightAbove = 80.0f;
			this->lockOnQuery.chained_MAYBE = this->lockedOn_MAYBE;
			this->lockOnQuery.angle = 0x3555;
			this->lockOnQuery.minDistance = 0;
			this->lockOnQuery.value = this->cameraActID;
			this->lockOnQuery.excludeOwner = this->m_ActID;
			this->lockOnQuery.queryTeam = this->team;
			if (this->heldItem == ITEM_BALL) {
				this->lockOnQuery.typeMask |= 1;
				this->lockOnQuery.teamMode_MAYBE = 1;
			} else {
				this->lockOnQuery.teamMode_MAYBE = 0;
				this->lockOnQuery.typeMask |= 1;
			}
			g_pointRegistry.AddQuery(&this->lockOnQuery);
		}
	}
}

// Address: 0x0008B200
// Status: matching
// Takes the result of the lock-on query: the lock-on point and camera mode
// (locked on while the point is held, toggled by the lock button), or for a
// player without a camera how long he has targeted the same other player.
// Also whether the point the player owns (ownLockOnPoint) is targeted.
void CPlayer::TakeLockOn() {
	RegisteredPoint * point;
	CPlayerInput * state = (CPlayerInput *)this->getParentAction();
	if (state->cutsceneActive_MAYBE != 0) {
		return;
	}
	// port: a race session's racer (Player/NetGhost.cpp) as a player with a camera in every machine's game
	if (g_lpActMan->GetAction(this->cameraActID) != NULL || NetSessionPlayer(this)) {
		this->lockOnPointId = this->lockOnQuery.result;
		if (this->lockOnPointId != -1) {
			point = g_pointRegistry.FindPoint(this->lockOnPointId);
			if (point != NULL) {
				this->lockonCamPos = point->position;
			}
		}
		if (this->lockOnPointId != -1 && (point = g_pointRegistry.FindPoint(this->lockOnPointId)) != NULL && point->lockTarget_MAYBE) {
			if (!this->lockedOn_MAYBE) {
				this->lockedOn_MAYBE = 1;
				this->cameraBehind_MAYBE = 0;
				this->cameraMode = CAMMODE_LOCKON;
			}
		} else if (this->lockedOn_MAYBE && this->cameraMode != CAMMODE_LOCKON) {
			this->lockedOn_MAYBE = 0;
			this->cameraMode = CAMMODE_DEFAULT;
		} else if (this->getInputMask_MAYBE() & 0x400000) {
			if (this->lockedOn_MAYBE) {
				this->lockedOn_MAYBE = 0;
				this->cameraMode = CAMMODE_DEFAULT;
			} else if (this->lockOnPointId != -1 && g_pointRegistry.FindPoint(this->lockOnPointId) != NULL) {
				this->lockedOn_MAYBE = 1;
				this->cameraBehind_MAYBE = 0;
				this->cameraMode = CAMMODE_LOCKON;
				if (g_lpActMan->GetAction(this->cameraActID) != NULL) {   // port: (heard by the one whose it is)
					this->PlayLockOn();
				}
			}
		} else if (this->lockedOn_MAYBE && this->lockOnPointId == -1) {
			this->lockedOn_MAYBE = 0;
			this->cameraMode = CAMMODE_DEFAULT;
		}
	} else if (g_playerFrame) {
		if (this->lockOnPointId == this->lockOnQuery.result && this->lockOnPointId != -1 &&
		    (point = g_pointRegistry.FindPoint(this->lockOnPointId)) != NULL) {
			this->lockonCamPos = point->position;
			if (point->team != this->team) {
				this->lockOnFrames++;
			} else {
				this->lockOnFrames = 0;
			}
		} else {
			this->lockOnFrames = 0;
		}
		this->lockOnPointId = this->lockOnQuery.result;
	}
	this->targeted = 0;
	point = g_pointRegistry.FindPoint(this->ownLockOnPoint);
	if (point != NULL && point->enabled && point->pickCount > 0) {
		this->targeted = 1;
	}
}

// Address: 0x0008B3E0
// Status: matching
// Looks for a rail (or, in movement state 5, a wall) ahead of position in
// the frame of the angles, from the first point of the player file to the
// same point moved along the heading by the step distance plus the speed
// (then between the second and third points): returns 2 when one is taken,
// as in FindRail. Otherwise probes the stage from from to the first
// point (then between the other two) and takes the surface hit: the angles
// and slopes of its normal, its plane in plane, its surface flags and kind,
// and for an object triangle the move of the point since the last frame
// (+0x190, +0x19C, MapBetweenTriangles). Returns 1 when the stage was hit,
// else 0. The search radius of state 5 is read one field past the move
// block (move[invincible + 1].trickJumpThresh, PlayerStats 0x140). The
// surface code is written once per probe, as the original has it twice.
// The second probe's object arm passes the triangle and its last-frame copy
// to MapBetweenTriangles/TriangleTurn the other way round from the first probe
// (previous = tri.v, tri = previous): at the shared tail the original holds
// previous in [esp+0x38] and tri in edi, and the second probe's arm stores
// object + 0x24 into the first and leaves the object itself in edi. A defect
// of the original (LandOnGrindSurface passes them in the second probe's order);
// the source keeps it.
// Shape needed for the match: result = 1 opens all four arms (VC7 hoists it
// above the object/stage branch of both probes); the object arms read
// through a block-scope object pointer, copy the point directly and set
// previous, tri and moved after the plane call (as in LandOnGrindSurface); hit is
// declared in each probe's block; the forward vector of the heading and the
// state-5 sweep delta are block locals of their own, so the hit point v is
// not address-taken and VC7 may schedule its copy loads ahead of the stores
// (all three share one slot, as in the original).
int CPlayer::FindRailOrWallAhead(D3DVECTOR * position, int * angles, D3DVECTOR * from, CollisionPlane * plane) {
	SegmentHits probe;
	D3DVECTOR dir;
	D3DVECTOR points[4];
	GrindPathHits hits;
	D3DVECTOR * previous;
	D3DVECTOR * tri;
	D3DVECTOR normal;
	int result;
	D3DVECTOR v;
	UINT attribute;
	UINT flags;
	D3DVECTOR * moved;
	BOOL found;
	float best;
	PushIdentityMatrix();
	RotateX(angles[0]);
	RotateZ(angles[2]);
	RotateY(angles[1]);
	{
		float forward[3];
		forward[0] = 0.0f;
		forward[1] = 0.0f;
		forward[2] = 1.0f;
		TransformNormal(&dir.x, forward);
	}
	dir.y = 1.0f;
	PopMatrix();
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&position->x);
	RotateX(angles[0]);
	RotateZ(angles[2]);
	RotateY(angles[1]);
	TransformVertex(&points[0].x, &this->somePlayerFile1[0].x);
	TransformVertex(&points[1].x, &this->somePlayerFile1[1].x);
	TransformVertex(&points[2].x, &this->somePlayerFile1[2].x);
	if (this->speedForwards >= 0.0f) {
		SetTranslateTransformed(0.0f, 0.0f, this->stats->move[this->invincible].stepDistance + this->speedForwards * g_playerStep);
	} else {
		SetTranslateTransformed(0.0f, 0.0f, this->speedForwards * g_playerStep - this->stats->move[this->invincible].stepDistance);
	}
	TransformVertex(&points[3].x, &this->somePlayerFile1[0].x);
	PopMatrix();
	result = 0;
	if (vDist(&points[0], &points[3]) > 0.0f && this->halfpipeSkating_MAYBE == 0 && this->skipRailSearch_MAYBE == 0
	    && !(this->movementState <= 1 && PlayerTickRailWait(this))) {
		if (this->movementState == 5) {
			D3DVECTOR delta;
			delta.x = points[3].x - points[0].x;
			delta.y = points[3].y - points[0].y;
			delta.z = points[3].z - points[0].z;
			if (!g_collisionManager.FindRails(&this->stageQuery.results, &points[0], &points[3], this->stats->move[this->invincible + 1].trickJumpThresh, &hits, &delta, 0, 0x3F, -1)) {
				goto ground;
			}
		} else if (!g_collisionManager.FindRails(&this->stageQuery.results, &points[0], &points[3], this->stats->move[this->invincible].railSearchRadius, &hits, &dir, 0, 0x3B, -1) &&
		           !g_collisionManager.FindRails(&this->stageQuery.results, &points[1], &points[2], this->stats->move[this->invincible].railSearchRadius, &hits, &dir, 0, 0x3B, -1)) {
			goto ground;
		}
		found = FALSE;
		best = 100.0f;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (best > hits.stage[i].distance) {
				best = hits.stage[i].distance;
				*position = hits.stage[i].point;
				this->railPath = hits.stage[i].path;
				this->railSegment = hits.stage[i].segment;
				this->railT = hits.stage[i].t;
				this->railForward = hits.stage[i].forward;
				this->TakeRailSide();
				found = TRUE;
				this->railFound = TRUE;
			}
		}
		if (!this->ParentStateIsThree()) {
			for (i = 0; i < hits.objectCnt; i++) {
				if (best > hits.object[i].distance) {
					best = hits.object[i].distance;
					*position = hits.object[i].point;
					this->railObjectPath = hits.object[i].rail;
					this->railSegment = hits.object[i].segment;
					this->railT = hits.object[i].t;
					this->railForward = hits.object[i].forward;
					this->TakeObjectRailSide();
					this->railObjectId = hits.object[i].id;
					this->railFound = FALSE;
					found = TRUE;
				}
			}
		}
		if (found) {
			return 2;
		}
	}
ground:
	previous = NULL;
	tri = NULL;
	moved = NULL;
	if (vDist(from, &points[0]) > 0.0f &&
	    g_collisionManager.TraceSegment(&this->stageQuery.results, from, &points[0], &probe, 0x3293, -1)) {
		void * hit;
		if (g_collisionManager.NearestContact(&probe, &hit)) {
			result = 1;
			SegmentObjectHit * object = (SegmentObjectHit *)hit;
			v = object->tri.point;
			normal = object->tri.normal;
			attribute = object->tri.attribute;
			flags = object->tri.flags;
			MakePlane((float *)plane, (float *)&object->tri.vertices[0], (float *)&object->tri.vertices[1], (float *)&object->tri.vertices[2]);
			this->groundObjectId = object->objectId;
			previous = object->vertices;
			tri = object->tri.vertices;
			moved = &object->tri.point;
		} else {
			result = 1;
			v = ((SegmentStageHit *)hit)->point;
			normal = ((SegmentStageHit *)hit)->normal;
			attribute = ((SegmentStageHit *)hit)->attribute;
			flags = ((SegmentStageHit *)hit)->flags;
			MakePlane((float *)plane, (float *)&((SegmentStageHit *)hit)->vertices[0], (float *)&((SegmentStageHit *)hit)->vertices[1], (float *)&((SegmentStageHit *)hit)->vertices[2]);
			this->groundObjectId = -1;
		}
	} else if (g_collisionManager.TraceSegment(&this->stageQuery.results, &points[1], &points[2], &probe, 0x3293, -1)) {
		void * hit;
		if (g_collisionManager.NearestContact(&probe, &hit)) {
			result = 1;
			SegmentObjectHit * object = (SegmentObjectHit *)hit;
			v = object->tri.point;
			normal = object->tri.normal;
			attribute = object->tri.attribute;
			flags = object->tri.flags;
			MakePlane((float *)plane, (float *)&object->tri.vertices[0], (float *)&object->tri.vertices[1], (float *)&object->tri.vertices[2]);
			this->groundObjectId = object->objectId;
			previous = object->tri.vertices;
			tri = object->vertices;
			moved = &object->tri.point;
		} else {
			result = 1;
			v = ((SegmentStageHit *)hit)->point;
			normal = ((SegmentStageHit *)hit)->normal;
			attribute = ((SegmentStageHit *)hit)->attribute;
			flags = ((SegmentStageHit *)hit)->flags;
			MakePlane((float *)plane, (float *)&((SegmentStageHit *)hit)->vertices[0], (float *)&((SegmentStageHit *)hit)->vertices[1], (float *)&((SegmentStageHit *)hit)->vertices[2]);
			this->groundObjectId = -1;
		}
	}
	if (result) {
		angles[0] = this->Pitch(&normal);
		angles[2] = this->Roll(&normal);
		this->downHeading = this->DownHeading(angles);
		if (flags & 0x10) {
			this->slopeAngle = 0;
			this->slideSlopeAngle = this->SlopeAngle(angles[1], &normal);
			this->angleFromUp = 0;
			angles[0] = 0;
			angles[2] = 0;
		} else {
			int turn = this->SlopeAngle(angles[1], &normal);
			this->slopeAngle = turn;
			if (flags & 0x2000) {
				this->slopeAngle = -ABS(turn);
			}
			this->slideSlopeAngle = 0;
			this->angleFromUp = this->AngleFromUp(&normal);
		}
		if (previous != NULL && tri != NULL && moved != NULL) {
			this->MapBetweenTriangles(&this->triangleMove, previous, tri, moved);
			this->triangleTurn = this->TriangleTurn(previous, tri, angles);
			SurfaceMove(this, previous, tri);
		} else {
			this->triangleMove.x = 0.0f;
			this->triangleMove.y = 0.0f;
			this->triangleMove.z = 0.0f;
		}
		this->stageAttribute = attribute;
		this->surfaceFlags = flags;
		*position = v;
	}
	return result;
}

// Address: 0x0008BB60
// Status: matching
// Finds a free place for the player near position: tries eight headings
// (straight on, then alternately 45 degrees more to each side) at the
// player's step distance, and takes the first whose path is clear of the
// stage and whose five body points have no contacts.
void CPlayer::FindFreePlace(D3DVECTOR * position, int * angles) {
	int i;
	BOOL found;
	D3DVECTOR points[8];
	SegmentHits probe;
	CollisionContact contacts[20];
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&position->x);
	RotateX(angles[0]);
	RotateZ(angles[2]);
	RotateY(angles[1]);
	TransformVertex(&this->bodyPoints[0].x, &this->somePlayerFile1[3].x);
	TransformVertex(&this->bodyPoints[1].x, &this->somePlayerFile1[4].x);
	TransformVertex(&this->bodyPoints[2].x, &this->somePlayerFile1[5].x);
	TransformVertex(&this->bodyPoints[3].x, &this->somePlayerFile1[6].x);
	TransformVertex(&this->bodyPoints[4].x, &this->somePlayerFile1[7].x);
	found = FALSE;
	for (i = 0; i < 8; i++) {
		if (found) {
			break;
		}
		PushMatrix();
		int angle = i;
		if (angle != 0) {
			if (angle & 1) {
				angle = ((angle - 1) / 2 + 1) << 13;
			} else {
				angle = -0x2000 - (((angle - 1) / 2) << 13);
			}
		}
		RotateY(angle);
		if (this->speedForwards < 0.0f) {
			TranslateZ(-this->stats->move[this->invincible].stepDistance);
		} else {
			TranslateZ(this->stats->move[this->invincible].stepDistance);
		}
		TransformVertex(&points[0].x, &this->somePlayerFile1[0].x);
		TransformVertex(&points[1].x, &this->somePlayerFile1[1].x);
		TransformVertex(&points[2].x, &this->somePlayerFile1[2].x);
		TransformVertex(&points[3].x, &this->somePlayerFile1[3].x);
		TransformVertex(&points[4].x, &this->somePlayerFile1[4].x);
		TransformVertex(&points[5].x, &this->somePlayerFile1[5].x);
		TransformVertex(&points[6].x, &this->somePlayerFile1[6].x);
		TransformVertex(&points[7].x, &this->somePlayerFile1[7].x);
		if (!g_collisionManager.TraceSegment(&this->stageQuery.results, &points[1], &points[2], &probe, 0x200, -1)) {
			PushIdentityMatrix();
			SetTranslateTransformedCoord(&points[0].x);
			RotateX(angles[0]);
			RotateZ(angles[2]);
			RotateY(angles[1]);
			UINT count = this->SweepSphere(&this->bodyPoints[0], &points[3], 0, contacts, 0, 0x1124, this->stats->move[this->invincible].stepDistance);
			count = this->SweepSphere(&this->bodyPoints[1], &points[4], 0, contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
			count = this->SweepSphere(&this->bodyPoints[2], &points[5], 0, contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
			count = this->SweepSphere(&this->bodyPoints[3], &points[6], 0, contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
			count = this->SweepSphere(&this->bodyPoints[4], &points[7], 0, contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
			PopMatrix();
			if (count == 0) {
				*position = points[0];
				this->slopeAngle = 0;
				this->slideSlopeAngle = 0;
				this->angleFromUp = 0;
				this->pitch = 0;
				found = TRUE;
				angles[0] = 0;
				angles[2] = 0;
			}
		}
		PopMatrix();
	}
	PopMatrix();
}

// Address: 0x0008BF30
// Status: matching
// FindRail for a rail ahead of the player: the segment from from to
// point, both ends moved one step (move[].stepDistance) along the heading in the
// player's pitch; searches up or down by the player's height against
// railSearchY_MAYBE. The second argument is not used.
BOOL CPlayer::FindRailAhead(D3DVECTOR * point, int * angles, D3DVECTOR * from) {
	D3DVECTOR up;
	float forward[3];
	D3DVECTOR dir;
	GrindPathHits hits;
	D3DVECTOR segment[2];
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&from->x);
	RotateY(this->angleY);
	RotateX(-this->pitch);
	forward[0] = 0.0f;
	forward[1] = 0.0f;
	forward[2] = 1.0f;
	if (!(this->speedForwards >= 0.0f)) {
		forward[2] = -1.0f;
	}
	TransformNormal(&dir.x, forward);
	dir.y = 0.0f;
	if (this->speedForwards >= 0.0f) {
		SetTranslateTransformed(0.0f, 0.0f, this->stats->move[this->invincible].stepDistance);
	} else {
		SetTranslateTransformed(0.0f, 0.0f, -this->stats->move[this->invincible].stepDistance);
	}
	TransformVertex(&segment[0].x, NULL);
	PopMatrix();
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&point->x);
	RotateY(this->angleY);
	RotateX(-this->pitch);
	if (this->speedForwards >= 0.0f) {
		SetTranslateTransformed(0.0f, 0.0f, this->stats->move[this->invincible].stepDistance);
	} else {
		SetTranslateTransformed(0.0f, 0.0f, -this->stats->move[this->invincible].stepDistance);
	}
	TransformVertex(&segment[1].x, NULL);
	PopMatrix();
	up.x = 0.0f;
	up.z = 0.0f;
	up.y = -1.0f;
	if (!(this->position.y < this->railSearchY_MAYBE)) {
		up.y = 1.0f;
	}
	UINT mask = this->grindMaskFlag_MAYBE ? 0x33 : 0x3F;
	if ((vDist(from, point) > 0.0f &&
	     g_collisionManager.FindRails(&this->stageQuery.results, from, point, this->stats->move[this->invincible].railSearchRadius, &hits, &dir, &up, mask, -1)) ||
	    (vDist(&segment[0], &segment[1]) > 0.0f &&
	     g_collisionManager.FindRails(&this->stageQuery.results, &segment[0], &segment[1], this->stats->move[this->invincible].railSearchRadius, &hits, &dir, &up, mask, -1))) {
		BOOL found = FALSE;
		float best = 100.0f;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (best > hits.stage[i].distance) {
				best = hits.stage[i].distance;
				*point = hits.stage[i].point;
				this->railPath = hits.stage[i].path;
				this->railSegment = hits.stage[i].segment;
				this->railT = hits.stage[i].t;
				if (this->speedForwards >= 0.0f) {
					this->railForward = hits.stage[i].forward;
				} else {
					this->railForward = hits.stage[i].forward == FALSE;
				}
				this->TakeRailSide();
				found = TRUE;
				this->railFound = TRUE;
			}
		}
		if (!this->ParentStateIsThree()) {
			for (i = 0; i < hits.objectCnt; i++) {
				if (best > hits.object[i].distance) {
					best = hits.object[i].distance;
					*point = hits.object[i].point;
					this->railObjectPath = hits.object[i].rail;
					this->railSegment = hits.object[i].segment;
					this->railT = hits.object[i].t;
					if (this->speedForwards >= 0.0f) {
						this->railForward = hits.object[i].forward;
					} else {
						this->railForward = hits.object[i].forward == FALSE;
					}
					this->TakeObjectRailSide();
					this->railObjectId = hits.object[i].id;
					this->railFound = FALSE;
					found = TRUE;
				}
			}
		}
		if (found) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x0008C360
// Status: matching
// FindSideWall for rails, in the frame of the angles (the rail search of
// FindRail along the player's side).
BOOL CPlayer::FindSideRail(D3DVECTOR * from, D3DVECTOR * point, int * angles) {
	D3DVECTOR dir;
	GrindPathHits hits;
	D3DVECTOR points[3];
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&point->x);
	RotateX(angles[0]);
	RotateZ(angles[2]);
	RotateY(angles[1]);
	TransformVertex(&points[0].x, &this->somePlayerFile1[14].x);
	TransformVertex(&points[1].x, &this->somePlayerFile1[15].x);
	TransformVertex(&points[2].x, &this->somePlayerFile1[16].x);
	PopMatrix();
	if (vDist(from, &points[0]) > 0.0f &&
	    g_collisionManager.FindRails(&this->stageQuery.results, from, &points[0], this->stats->move[this->invincible].railSearchRadius, &hits, NULL, 0, 0x33, -1)) {
		BOOL found = FALSE;
		float best = 100.0f;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (best > hits.stage[i].distance) {
				best = hits.stage[i].distance;
				*point = hits.stage[i].point;
				this->railPath = hits.stage[i].path;
				this->railSegment = hits.stage[i].segment;
				this->railT = hits.stage[i].t;
				this->railForward = hits.stage[i].forward;
				this->TakeRailSide();
				found = TRUE;
				this->railFound = TRUE;
			}
		}
		if (!this->ParentStateIsThree()) {
			for (i = 0; i < hits.objectCnt; i++) {
				if (best > hits.object[i].distance) {
					best = hits.object[i].distance;
					*point = hits.object[i].point;
					this->railObjectPath = hits.object[i].rail;
					this->railSegment = hits.object[i].segment;
					this->railT = hits.object[i].t;
					this->railForward = hits.object[i].forward;
					this->TakeObjectRailSide();
					this->railObjectId = hits.object[i].id;
					this->railFound = FALSE;
					found = TRUE;
				}
			}
		}
		if (found) {
			return TRUE;
		}
	}
	vDiff(&dir, &points[0], from);
	vNormalized(&dir, &dir);
	if (g_collisionManager.FindRails(&this->stageQuery.results, &points[1], &points[2], this->stats->move[this->invincible].railSearchRadius, &hits, &dir, 0, 0x33, -1)) {
		BOOL found = FALSE;
		float best = 100.0f;
		UINT i;
		for (i = 0; i < hits.stageCnt; i++) {
			if (best > hits.stage[i].distance) {
				best = hits.stage[i].distance;
				*point = hits.stage[i].point;
				this->railPath = hits.stage[i].path;
				this->railSegment = hits.stage[i].segment;
				this->railT = hits.stage[i].t;
				this->railForward = hits.stage[i].forward;
				this->TakeRailSide();
				found = TRUE;
				this->railFound = TRUE;
			}
		}
		if (!this->ParentStateIsThree()) {
			for (i = 0; i < hits.objectCnt; i++) {
				if (best > hits.object[i].distance) {
					best = hits.object[i].distance;
					*point = hits.object[i].point;
					this->railObjectPath = hits.object[i].rail;
					this->railSegment = hits.object[i].segment;
					this->railT = hits.object[i].t;
					this->railForward = hits.object[i].forward;
					this->TakeObjectRailSide();
					this->railObjectId = hits.object[i].id;
					this->railFound = FALSE;
					found = TRUE;
				}
			}
		}
		if (found) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x0008C790
// Status: matching
// Lands the player on the surface under the rail he grinds: tests a segment
// across the rail (5 to each side, 1 below) and takes the point and the
// surface angles; on a moving object also how far it moved and turned
// since the last frame (+0x190, +0x19C).
// forward is block-scoped (the original frame is 0x78 bytes), the three
// pointers are cleared just before the probe and the result is a single
// variable set there. The segment ends are one seg[2] array (two separate
// vectors take the wrong slots). The offsets side * 5 are written in each
// statement (VC7 shares them): with offset locals the z offset is stored and
// reloaded instead of kept on the FPU (fst; fadd [z]).
// The object arm reads through a block-scope object pointer (the original
// keeps it in ebx, which then serves as previous), copies the point
// directly and sets current, moved and previous after the plane call, in
// that order: VC7 shares &tri.point with moved (ebp) and spills the
// triangle pointer across the call into moved's slot, as the original does.
// hit is declared in the probe's block: at function scope it ranks above
// moved and the clearing of moved lands in the wrong slot (score 13).
BOOL CPlayer::LandOnGrindSurface() {
	BOOL result;
	D3DVECTOR * moved;
	UINT flags;
	UINT attribute;
	D3DVECTOR normal;
	D3DVECTOR side;
	D3DVECTOR * current;
	D3DVECTOR * previous;
	float down[3];
	D3DVECTOR dir;
	SegmentHits probe;
	D3DVECTOR point;
	D3DVECTOR seg[2];
	int yaw = ATan(this->railDirection.x, this->railDirection.z);
	{
		float forward[3];
		PushIdentityMatrix();
		RotateY(yaw);
		forward[0] = 0.0f;
		forward[1] = 0.0f;
		forward[2] = 1.0f;
		TransformNormal(&dir.x, forward);
		PopMatrix();
	}
	down[0] = 0.0f;
	down[1] = -1.0f;
	down[2] = 0.0f;
	if (this->railFlags & 4) {
		if (this->railForward) {
			vVecProd(&side, (D3DVECTOR *)down, &dir);
		} else {
			vVecProd(&side, &dir, (D3DVECTOR *)down);
		}
	} else if (this->railForward) {
		vVecProd(&side, &dir, (D3DVECTOR *)down);
	} else {
		vVecProd(&side, (D3DVECTOR *)down, &dir);
	}
	vNormalized(&side, &side);
	seg[0] = this->position;
	seg[1] = this->position;
	seg[0].y -= 1.0f;
	seg[0].x += side.x * 5.0f;
	seg[0].y += side.y * 5.0f;
	seg[0].z += side.z * 5.0f;
	seg[1].y -= 1.0f;
	seg[1].x -= side.x * 5.0f;
	seg[1].y -= side.y * 5.0f;
	seg[1].z -= side.z * 5.0f;
	result = FALSE;
	moved = NULL;
	current = NULL;
	previous = NULL;
	if (g_collisionManager.TraceSegment(&this->stageQuery.results, &seg[0], &seg[1], &probe, 0x80, -1)) {
		void * hit;
		if (g_collisionManager.NearestContact(&probe, &hit)) {
			SegmentObjectHit * object = (SegmentObjectHit *)hit;
			point = object->tri.point;
			normal = object->tri.normal;
			flags = object->tri.flags;
			attribute = object->tri.attribute;
			MakePlane((float *)&this->groundPlane, (float *)&object->tri.vertices[0], (float *)&object->tri.vertices[1], (float *)&object->tri.vertices[2]);
			this->groundObjectId = object->objectId;
			current = object->tri.vertices;
			moved = &object->tri.point;
			previous = object->vertices;
		} else {
			point = ((SegmentStageHit *)hit)->point;
			normal = ((SegmentStageHit *)hit)->normal;
			flags = ((SegmentStageHit *)hit)->flags;
			attribute = ((SegmentStageHit *)hit)->attribute;
			MakePlane((float *)&this->groundPlane, (float *)&((SegmentStageHit *)hit)->vertices[0], (float *)&((SegmentStageHit *)hit)->vertices[1], (float *)&((SegmentStageHit *)hit)->vertices[2]);
			this->groundObjectId = -1;
		}
		this->position = point;
		this->angleX = this->Pitch(&normal);
		this->angleZ = this->Roll(&normal);
		this->downHeading = this->angleY = this->DownHeading(&this->angleX);
		this->slopeAngle = this->SlopeAngle(this->angleY, &normal);
		this->slideSlopeAngle = 0;
		this->angleFromUp = this->AngleFromUp(&normal);
		if (current != NULL && previous != NULL && moved != NULL) {
			this->MapBetweenTriangles(&this->triangleMove, current, previous, moved);
			this->triangleTurn = this->TriangleTurn(current, previous, &this->angleX);
			SurfaceMove(this, current, previous);
		} else {
			this->triangleMove.x = 0.0f;
			this->triangleMove.y = 0.0f;
			this->triangleMove.z = 0.0f;
		}
		this->surfaceFlags = flags;
		this->stageAttribute = attribute;
		result = TRUE;
	}
	return result;
}

// Address: 0x0008CB40
// Status: matching
// Quality: stand-in (a goto into an if body that only shapes the code)
// Moves the player along the wall he runs on by the speed (as MoveOnPath
// moves along a path): the wall is a stage rail (wallFound) or the rail of
// the collision object wallObjectId, the position on it is the segment
// wallSegment and the fraction wallT, run backwards when wallForward is set.
// Writes the new point to out and keeps it in wallPoint while the wall goes
// on; past its ends asks FindSideWall for a wall from the old point
// (wallQueryOn says whether one was found). Returns the heading along the
// segment; when the position is already past an end, angle is returned
// uninitialized (FindSideWall does not write it), a defect of the original.
// The segment ends are one ends[2] array: as two vectors VC7 orders the
// stack slots a, b, d, saved by use, the array gives the original's d,
// saved, a, b. The segment index is a separate local in each direction's
// block: one function-scope index takes a register of its own, and VC7 then
// clears the fields through eax instead of keeping 0 in ebp up to the
// wallForward test (the original's ebp holds 0, then the index). In the forward
// loop the heading difference is written after the point, so VC7 keeps the
// shared differences on the FPU and stores d late.
int CPlayer::MoveAlongWall(D3DVECTOR * out) {
	float length;
	float pos;
	int prev;
	int angle = this->wallHeading;   // port: the heading kept when the position is past an end
	D3DVECTOR * wall;
	D3DVECTOR d;
	D3DVECTOR saved;
	D3DVECTOR ends[2];
	GrindPathNode * points;
	int count;
	wall = &this->wallPoint;
	saved = *wall;
	this->triangleMove.x = 0.0f;
	this->triangleMove.y = 0.0f;
	this->triangleMove.z = 0.0f;
	this->triangleTurn = 0;
	this->stagePushX = 0;
	this->stagePushY = 0;
	this->stagePushZ = 0;
	if (this->wallFound) {
		points = (this->wallPath)->nodes;
		count = (this->wallPath)->nodeCnt;
	} else {
		ObjectGrindPathNode * object = g_collisionManager.FindGrindPathNode(this->wallObjectId);
		points = object->nodes[object->nodeSet];
		count = object->nodeCnt;
	}
	*out = saved;
	if (this->wallForward) {
		int index = this->wallSegment;
		if (index > 0) {
			this->PathPointIndex(&ends[0], points, index - 1, count);
			this->PathPointIndex(&ends[1], points, index, count);
			length = vDist(&ends[0], &ends[1]);
			pos = (1.0f - this->wallT) * length + this->speedForwards * g_playerStep;
			prev = index - 1;
			do {
				if (pos > length) {
					pos -= length;
					index--;
					prev--;
					this->PathPointIndex(&ends[0], points, prev, count);
					this->PathPointIndex(&ends[1], points, index, count);
					length = vDist(&ends[0], &ends[1]);
				} else if (pos < 0.0f) {
					index++;
					prev++;
					this->PathPointIndex(&ends[0], points, prev, count);
					this->PathPointIndex(&ends[1], points, index, count);
					length = vDist(&ends[0], &ends[1]);
					pos += length;
				}
				if (length > 0.0f) {
					this->wallT = 1.0f - pos / length;
				} else {
					this->wallT = 1.0f;
				}
				this->wallSegment = index;
				this->PathPointIndex(&ends[0], points, prev, count);
				this->PathPointIndex(&ends[1], points, index, count);
				out->x = (ends[1].x - ends[0].x) * this->wallT + ends[0].x;
				out->y = (ends[1].y - ends[0].y) * this->wallT + ends[0].y;
				out->z = (ends[1].z - ends[0].z) * this->wallT + ends[0].z;
				d.x = ends[0].x - ends[1].x;
				d.z = ends[0].z - ends[1].z;
				angle = ATan(d.x, d.z);
			} while (pos > length || pos < 0.0f);
			if (index > 0 && index < count) {
				goto found;
			}
		}
	} else {
		int index = this->wallSegment;
		if (index < count) {
		this->PathPointIndex(&ends[0], points, index - 1, count);
		this->PathPointIndex(&ends[1], points, index, count);
		length = vDist(&ends[0], &ends[1]);
		pos = length * this->wallT + this->speedForwards * g_playerStep;
		prev = index - 1;
		do {
			if (pos > length) {
				pos -= length;
				index++;
				prev++;
				this->PathPointIndex(&ends[0], points, prev, count);
				this->PathPointIndex(&ends[1], points, index, count);
				length = vDist(&ends[0], &ends[1]);
			} else if (pos < 0.0f) {
				index--;
				prev--;
				this->PathPointIndex(&ends[0], points, prev, count);
				this->PathPointIndex(&ends[1], points, index, count);
				length = vDist(&ends[0], &ends[1]);
				pos += length;
			}
			if (length > 0.0f) {
				this->wallT = pos / length;
			} else {
				this->wallT = 0.0f;
			}
			this->wallSegment = index;
			this->PathPointIndex(&ends[0], points, prev, count);
			this->PathPointIndex(&ends[1], points, index, count);
			out->x = (ends[1].x - ends[0].x) * this->wallT + ends[0].x;
			out->y = (ends[1].y - ends[0].y) * this->wallT + ends[0].y;
			out->z = (ends[1].z - ends[0].z) * this->wallT + ends[0].z;
			d.x = ends[1].x - ends[0].x;
			d.z = ends[1].z - ends[0].z;
			angle = ATan(d.x, d.z);
		} while (pos > length || pos < 0.0f);
		if (index > 0 && index < count) {
			goto found;
		}
		}
	}
	if (this->FindSideWall(&saved, out, &angle)) {
	found:
		this->wallQueryOn = 1;
		*wall = *out;
		return angle;
	}
	this->wallQueryOn = 0;
	return angle;
}

// Address: 0x0008D040
// Status: matching
// Bumping into something while skating fast: picks the reaction by the kind
// of the contact (requestedAnimation) and starts it; a cylinder contact only plays a
// voice once. The flag is one variable stored at the end (the original keeps
// 1 in eax for that store and 0 in edi from the entry); the voice choice is
// an if/else into a local, where the ternary computes it in ecx or edx.
void CPlayer::Bump() {
	BOOL contact = FALSE;
	if (this->speedForwards > 1.3888888f) {
		UINT kind = this->SphereContactKind();
		if (kind != 0) {
			switch (this->currentAnimation) {
			case 0x87:
				this->requestedAnimation = 0x88;
				this->PlayShoutVoice_MAYBE();
				break;
			case 0x85:
				this->requestedAnimation = 0x86;
				this->PlayShoutVoice_MAYBE();
				break;
			default:
				switch (kind) {
				case 1:
					this->requestedAnimation = this->playerRNG(100) < 50 ? 0x8F : 0x90;
					break;
				case 2:
					this->requestedAnimation = 0x8A;
					break;
				case 3:
					this->requestedAnimation = 0x89;
					break;
				case 4:
					this->requestedAnimation = 0x8E;
					break;
				case 5:
					this->requestedAnimation = 0x8D;
					break;
				case 6:
					this->requestedAnimation = 0x8C;
					break;
				case 7:
					this->requestedAnimation = 0x8B;
					break;
				}
				break;
			}
			this->animationLocked = 1;
			this->PlayBump();
			int voice;
			if (this->playerRNG(100) < 50) {
				voice = 0x85;
			} else {
				voice = 0x87;
			}
			this->bumpAnimation = voice;
			contact = TRUE;
		} else if (this->CylinderHitsStage()) {
			if (!this->bumped) {
				int voice;
				if (this->playerRNG(100) < 50) {
					voice = 0x85;
				} else {
					voice = 0x87;
				}
				this->bumpAnimation = voice;
				this->PlayThrowVoice();
			}
			contact = TRUE;
		}
	} else if (this->bumped && this->animationLocked) {
		this->animationLocked = 0;
	}
	this->bumped = contact;
}

// Address: 0x0008D1E0
// Status: matching
// The reaction for a contact of type 0 (SphereContactKind0).
void CPlayer::BumpType0() {
	switch (this->SphereContactKind0()) {
	case 2:
		this->requestedAnimation = 0x8A;
		break;
	case 3:
		this->requestedAnimation = 0x89;
		break;
	case 4:
		this->requestedAnimation = 0x8E;
		break;
	case 5:
		this->requestedAnimation = 0x8D;
		break;
	case 6:
		this->requestedAnimation = 0x8C;
		break;
	case 7:
		this->requestedAnimation = 0x8B;
		break;
	default:
		this->requestedAnimation = this->playerRNG(100) < 50 ? 0x8F : 0x90;
		break;
	}
}

// Address: 0x0008D280
// Status: matching
// Spraying. The spray button (or a held spray, sprayHeldLong and autoskateSpraying_MAYBE)
// arms hasSprayCan once per spray delay when the player has a can. In a tag
// the player can paint (TagUnderPlayer): shows the tag overlay and the nearest
// mark not yet the player's, and while armed paints it: a big tag (excluded from the
// progress) loses one point of its stamina per can, or gains a third while
// the owner sprays it back; a small tag takes the nearest mark at once. Out
// of tags a held spray still empties a can every 180 frames.
// parentStateIsFour() is called in both arms of the tag test; VC7 hoists the
// call above the test (the original then tests eax directly, test eax,eax).
// The rival ownership written here is rivalOwners (stores at +0xb4), not
// backTagState at 0xA8.
// Matching notes: the mark loops index the packed states with i * 3, which
// VC7 strength-reduces into its own counter set inside the loop guard (a
// separate shift variable stepped by 3 gives other registers in every loop).
// The two search loops name the shifted state (`state`); without it the first
// one loads in another order. The packed updates clear and set in separate
// statements (the original stores twice per field). The tag-query result is
// named (`markIndex`): tested directly it gives test eax,eax instead of
// cmp eax,ebx. The mark's position is taken before GetAction (markPoint),
// as the original computes it before that call. type compares unsigned
// (jb), so the original field was probably not the signed eTAGTYPE.
// The inTag/sprayed bookkeeping after the no-tag arm keeps the original's
// shared tail; cameras are block locals.
void CPlayer::spray_MAYBE() {
	BOOL fresh = FALSE;
	BOOL wantSpray = FALSE;
	BOOL sprayed = FALSE;
	BOOL inTag = FALSE;
	CSysTagManagerChild * tag;
	if (this->sprayDelay > 0) {
		this->sprayDelay--;
	}
	if (this->talkTrigger.entered_MAYBE == 0 && this->talking == 0) {
		if ((this->getInputMask_MAYBE() & 4) || this->sprayHeldLong || this->autoskateSpraying_MAYBE) {
			wantSpray = TRUE;
			if (this->sprayDelay == 0) {
				if (this->cansGreaterOrEqual(1)) {
					this->hasSprayCan = TRUE;
					fresh = TRUE;
				} else {
					this->hasSprayCan = FALSE;
				}
				this->sprayDelay = (int)(this->stats->sprayDelay * 60.0f);
			}
		} else {
			this->hasSprayCan = FALSE;
			this->outlineTagId = -1;
		}
	} else {
		this->outlineTagId = -1;
	}
	tag = g_lpTagManager.FindTag(this->tagQuery.tagID);
	if (tag != NULL) {
		if (this->parentStateIsFour() && this->autoskateNoTag_MAYBE) {
			this->autoskateNoTag_MAYBE = 0;
		}
		int markIndex = this->TagUnderPlayer(tag);
		if (markIndex >= 0) {
			inTag = TRUE;
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
			if (!this->tagOverlayShown) {
				if (camera != NULL) {
					SetWindowParts(camera->textOverlayID_MAYBE, 0x1000000, TRUE);
				}
				this->tagOverlayShown = 1;
			}
			if (tag->excludeFromTagProgress) {
				if (!this->onExcludedTag) {
					this->onExcludedTag = 1;
				}
				this->excludedTagPoint = tag->position;
			} else if (this->onExcludedTag) {
				this->onExcludedTag = 0;
			}
			if (!tag->excludeFromTagProgress) {
				float bestDistance = 1000.0f;
				int best = -1;
				for (UINT i = 0; i < tag->GMarkCnt; i++) {
					DWORD state = tag->frontTagState >> (i * 3);
					if ((state & 7) != this->controllerIndex &&
					    someVecsDirectionCheck(&this->position, tag->marks[i].volume.points)) {
						float distance;
						if (this->sprayTagId != tag->id) {
							distance = vDist(&tag->marks[i].cameraPosition, &this->position);
						} else {
							distance = vDist(&tag->marks[i].cameraPosition, &this->sprayTarget);
						}
						if (distance < bestDistance) {
							bestDistance = distance;
							best = i;
						}
					}
				}
				UINT overlay = tag->id | best;
				if (this->markOverlayShown) {
					if (overlay != this->markOverlayId) {
						if (camera != NULL) {
							UpdateWindowSprite(camera->textOverlayID_MAYBE, this->markOverlayId, NULL, 3);
						}
						if (best != -1) {
							this->markOverlayId = overlay;
							if (camera != NULL) {
								UpdateWindowSprite(camera->textOverlayID_MAYBE, overlay, &tag->marks[best].position, 0);
							}
						} else {
							this->markOverlayShown = 0;
						}
					}
				} else if (best != -1) {
					this->markOverlayId = overlay;
					if (camera != NULL) {
						UpdateWindowSprite(camera->textOverlayID_MAYBE, overlay, &tag->marks[best].position, 0);
					}
					this->markOverlayShown = 1;
				}
				if (best != -1 && this->outlineTagId != tag->id) {
					this->outlineTagId = -1;
				}
			} else if (this->markOverlayShown) {
				this->markOverlayShown = 0;
				if (camera != NULL) {
					UpdateWindowSprite(camera->textOverlayID_MAYBE, this->markOverlayId, NULL, 3);
				}
			}
			this->lockOnTagValue_MAYBE = tag->type;
			this->excludedTagPoint = tag->position;
			this->lastTagD0_MAYBE = tag->kind_MAYBE;
			this->lastTagStamina_MAYBE = tag->stamina;
			this->lastTagStaminaMax_MAYBE = tag->maxStamina;
		} else {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
			if (this->tagOverlayShown) {
				if (camera != NULL) {
					SetWindowParts(camera->textOverlayID_MAYBE, 0x1000000, FALSE);
				}
				this->tagOverlayShown = 0;
			}
			if (this->onExcludedTag) {
				this->onExcludedTag = 0;
			}
			if (this->markOverlayShown) {
				this->markOverlayShown = 0;
				if (camera != NULL) {
					UpdateWindowSprite(camera->textOverlayID_MAYBE, this->markOverlayId, NULL, 3);
				}
			}
			this->outlineTagId = -1;
		}
		if (this->hasSprayCan && !this->CountSetEntries()) {
			if (tag->excludeFromTagProgress) {
				if (this->team != tag->team) {
					if (tag->stamina > 0.0f) {
						sprayed = TRUE;
						if (fresh) {
							this->sprayingBigTag_MAYBE = 1;
							this->sprayPlaying = 1;
							this->sprayFrame = 0.0f;
							this->sprayAnimation = this->SprayAnimation(&tag->marks->cameraPosition);
							this->subtractCans(1);
							this->playSpraySound();
							this->tagOutline = NULL;
							this->ReportPaint(&tag->marks->position);
							this->playShortOrLongVoice();
						}
						tag->stamina -= 1.0f;
						tag->rivalOwners &= ~7;
						tag->rivalOwners |= (this->team & 7);
						this->graffitiCamPos.x = tag->marks->cameraPosition.x;
						this->graffitiCamPos.y = tag->marks->cameraPosition.y;
						this->graffitiCamPos.z = tag->marks->cameraPosition.z;
						tag->frontTagState &= ~7;
						tag->frontTagState |= (this->controllerIndex & 7);
						if (tag->stamina <= 0.0f) {
							tag->stamina = 0.0f;
							new SprayTagTimer(this, eACTID_NOTINDEXED, eACTFLAG_NONE, this->tagQuery.tagID, &tag->frontTagState);
							this->PlayShoutVoice_MAYBE();
							this->PlayTagFinished();
						}
					}
				} else if (tag->stamina < tag->maxStamina && tag->stamina > 0.0f) {
					sprayed = TRUE;
					if (fresh) {
						this->sprayingBigTag_MAYBE = 1;
						this->sprayPlaying = 1;
						this->sprayFrame = 0.0f;
						this->sprayAnimation = this->SprayAnimation(&tag->marks->cameraPosition);
						this->subtractCans(1);
						this->playSpraySound();
						this->tagOutline = NULL;
						this->ReportPaint(&tag->marks->position);
					}
					this->graffitiCamPos.x = tag->marks->cameraPosition.x;
					this->graffitiCamPos.y = tag->marks->cameraPosition.y;
					this->graffitiCamPos.z = tag->marks->cameraPosition.z;
					if ((tag->stamina += 0.33333334f) >= tag->maxStamina) {
						tag->stamina = tag->maxStamina;
						tag->rivalOwners = -1;
						tag->frontTagState = -1;
					}
				}
			} else if (fresh) {
				float bestDistance = 1000.0f;
				int best = -1;
				UINT i;
				for (i = 0; i < tag->GMarkCnt; i++) {
					DWORD state = tag->frontTagState >> (i * 3);
					if ((state & 7) != this->controllerIndex &&
					    someVecsDirectionCheck(&this->position, tag->marks[i].volume.points)) {
						float distance;
						if (this->sprayTagId != tag->id) {
							distance = vDist(&tag->marks[i].cameraPosition, &this->position);
						} else {
							distance = vDist(&tag->marks[i].cameraPosition, &this->sprayTarget);
						}
						if (distance < bestDistance) {
							bestDistance = distance;
							best = i;
						}
					}
				}
				if (best != -1) {
					if (tag->frontTagState == -1) {
						this->outlineTagId = tag->id;
					}
					UINT shift = best * 3;
					sprayed = TRUE;
					tag->frontTagState &= ~(7 << shift);
					tag->frontTagState |= (this->controllerIndex & 7) << shift;
					tag->rivalOwners &= ~(7 << shift);
					tag->rivalOwners |= (this->team & 7) << shift;
					new SprayTagTimer(this, eACTID_NOTINDEXED, eACTFLAG_NONE, this->tagQuery.tagID, &tag->frontTagState);
					D3DVECTOR * markPoint = &tag->marks[best].position;
					CEffectManager * child = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (child != NULL) {
						child->CreateEffect(0xC, markPoint, NULL);
					}
					if (this->sprayTagId != tag->id) {
						this->sprayTarget.x = tag->marks[best].cameraPosition.x;
						this->sprayTarget.y = tag->marks[best].cameraPosition.y;
						this->sprayTarget.z = tag->marks[best].cameraPosition.z;
					}
					this->graffitiCamPos.x = tag->marks[best].cameraPosition.x;
					this->graffitiCamPos.y = tag->marks[best].cameraPosition.y;
					this->graffitiCamPos.z = tag->marks[best].cameraPosition.z;
					this->subtractCans(1);
					this->playSpraySound();
					this->sprayingBigTag_MAYBE = 1;
					this->sprayPlaying = 1;
					this->sprayFrame = 0.0f;
					this->sprayAnimation = this->SprayAnimation(&tag->marks[best].cameraPosition);
					this->playSpraySound();
					this->tagOutline = tag->transformedPoints;
					if (this->parentStateIsFour()) {
						this->sprayDelay = 0;
					}
					for (i = 0; i < tag->GMarkCnt; i++) {
						if (((tag->rivalOwners >> (i * 3)) & 7) != this->team) {
							break;
						}
					}
					if (i >= tag->GMarkCnt) {
						tag->somePlayerIndex = this->controllerIndex;
						tag->graffitiWarsOwner = this->team;
					}
					PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
					if (camera != NULL && this->markOverlayShown) {
						this->markOverlayShown = 0;
						UpdateWindowSprite(camera->textOverlayID_MAYBE, this->markOverlayId, NULL, 3);
					}
					for (i = 0; i < tag->GMarkCnt; i++) {
						if (((tag->frontTagState >> (i * 3)) & 7) == 7) {
							break;
						}
					}
					if (i < tag->GMarkCnt) {
						this->playShortOrLongVoice();
					} else {
						if (camera != NULL) {
							// port: not online, where the count is of this player's game alone: the stage is every
							// player's to spray, and how much of it is whose is the gangs' own figures (Hud/GangWar.cpp)
							if (tag->tagIndex >= 3 && !NetGraffitiShared()) {
								SetWindowMissionFigures(camera->textOverlayID_MAYBE, 0);
							}
							g_ChallengeRegionManager.SetMemberState(this->challengeRegionMember, &this->position, 4, 0);
						}
						if (this->outlineTagId == tag->id && (UINT)tag->type >= 2) {
							this->playLongVoice3();
							if (tag->type == 4) {
								this->PlayProfKGoodJob();
							}
						} else {
							this->playShortOrLongVoice();
						}
						this->PlayTagFinished();
					}
				}
			}
		}
	} else {
		if (this->parentStateIsFour() && !this->autoskateNoTag_MAYBE) {
			this->autoskateNoTag_MAYBE = 1;
		}
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
		if (this->tagOverlayShown) {
			if (camera != NULL) {
				SetWindowParts(camera->textOverlayID_MAYBE, 0x1000000, FALSE);
			}
			this->tagOverlayShown = 0;
		}
		if (this->onExcludedTag) {
			this->onExcludedTag = 0;
		}
		if (this->markOverlayShown) {
			this->markOverlayShown = 0;
			if (camera != NULL) {
				UpdateWindowSprite(camera->textOverlayID_MAYBE, this->markOverlayId, NULL, 3);
			}
		}
		this->outlineTagId = -1;
	}
	if (inTag) {
		if (sprayed) {
			this->sprayTagId = this->tagQuery.tagID;
		}
	} else {
		this->sprayTagId = -1;
	}
	if (wantSpray) {
		if (sprayed) {
			this->sprayCanFrames = 180;
		}
		if (this->sprayCanFrames > 0) {
			this->sprayCanFrames--;
		}
		if (this->sprayCanFrames == 0) {
			if (this->cansGreaterOrEqual(1)) {
				this->subtractCans(1);
				this->playSpraySound();
				this->sprayingBigTag_MAYBE = 0;
				this->sprayFrame = 0.0f;
				this->tagOutline = NULL;
				this->sprayCanFrames = 180;
				this->sprayPlaying = 1;
				this->sprayAnimation = 0xF0;
				return;
			}
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
			if (camera != NULL) {
				StartWindowCanAnimation(camera->textOverlayID_MAYBE);
			}
			this->sprayCanFrames = 180;
		}
	} else if (this->sprayDelay == 0) {
		this->sprayCanFrames = 0;
	}
}

// Address: 0x0008DF80
// Status: matching
// Takes the deepest stage contact of the sphere query: pushes the player out
// of it (stagePushX, never down), and gives the animation (ContactAnimation), the
// speed to keep and the surface (contactController, contactTeam) for it. Returns 0 to
// stop, 1 by default, 9 and 10 for the two climbing kinds.
BOOL NetGhostNoLift(const CPlayer * player);   // port: NetGhost.cpp
int CPlayer::TakeStageContact(int * animation, float * speed, float scale) {
	D3DVECTOR dir;
	float depth = 0.0f;
	float push = 0.0f;
	int result = 1;
	ColliderResult * best = NULL;
	ColliderResult * contact = this->sphereQuery.results;
	if (contact != NULL) {
		do {
			if (contact->otherType == 0) {
				if (contact->depth > depth) {
					depth = contact->depth;
					dir = contact->normal;
					best = contact;
				}
				float length = vNorm(&contact->otherOffset);
				if (length > push) {
					push = length;
				}
			}
			contact = contact->next;
		} while (contact != NULL);
		if (best != NULL) {
			// a share of the overlap a frame: over the ticks of a frame that share, not that share each tick
			scale = PlayerApproach(scale);
			this->stagePushX = -(dir.x * depth * scale);
			this->stagePushY = -(dir.y * depth * scale);
			this->stagePushZ = -(dir.z * depth * scale);
			if (this->stagePushY < 0.0f || NetGhostNoLift(this)) {
				this->stagePushY = 0;
			}
		}
	}
	if (this->invulnerableTimer > 0) {
		return 0;
	}
	if (best != NULL) {
		*animation = this->ContactAnimation(best);
		switch (best->otherVariant_MAYBE) {
		case 1:
			result = 0;
			break;
		case 2:
			*speed = 1.6203704f;
			break;
		case 3:
			switch (best->selfVariant_MAYBE) {
			case 0:
				result = 10;
				break;
			case 2:
				result = 0;
				break;
			case 3:
				*speed = 1.6203704f;
				break;
			}
			break;
		default:
			*speed = vNorm(&best->otherOffset);
			switch (best->selfVariant_MAYBE) {
			case 2:
				result = 0;
				break;
			case 3:
				result = 9;
				NetGhostRammed(best->otherController_MAYBE);   // port: an online player's game is told (Player/NetGhost.cpp)
				break;
			}
			break;
		}
		this->contactController = best->otherController_MAYBE;
		this->contactTeam = best->otherTeam_MAYBE;
	} else {
		*animation = 0;
		*speed = 0;
	}
	return result;
}

// Address: 0x0020DAAC
UINT g_sphereColliderPartIds[12] = { 1, 1, 1, 4, 4, 4, 3, 3, 3, 2, 2, 2 };

extern int vsItems_MAYBE[8];

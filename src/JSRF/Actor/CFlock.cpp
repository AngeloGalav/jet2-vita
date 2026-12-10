/* JSRF Decompilation: JSRF/Actor/CFlock.cpp
Object 0x000C5830-0x000C668B: the mission object CFlock (vtable
0x001CDFF0) with the path node class CPathNode (vtable 0x001CE1B8)
whose two methods lie between its members.
*/

#include <string.h>
#include "../Mission/MissionObjectManager.hpp"
#include "../Mission/MissionMachine.hpp"
#include "MissionComponent.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x000C5830
// Status: matching
CFlock::CFlock(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CActBase(lpParent, ActID, Flags) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 4);
	this->formation = 0;
	this->region = 0;
	this->first = NULL;
	this->walker = NULL;
	this->flockState_MAYBE = NULL;
	this->routeBuffer = NULL;
	this->route = NULL;
	this->flags = 0;
	this->callback = NULL;
	memset(&this->offset, 0, sizeof(this->offset));
}

// Address: 0x000C58A0
// Status: matching
// Takes the distance to the player and runs the state machines. Marks the
// object (0x2000) while all the nodes of its path are marked.
// Runs every tick, and with it the walker and the state machine it drives: each moves by g_step and counts and
// decides on g_frame.
void CFlock::Exec0Default() {
	TICK_EVERY(this);
	this->playerDistance = vDist(&this->position, &g_missionPlayer->playerPosition);
	if (this->walker != NULL) {
		this->walker->Update();
	}
	if (this->flockState_MAYBE != NULL) {
		this->flockState_MAYBE->Exec0();
	}
	CPathNode * node = this->first;
	if (node != NULL) {
		UINT flags = this->flags | 0x2000;
		this->flags = flags;
		do {
			if ((node->flags & 0x2000) == 0) {
				this->flags = flags & ~0x2000;
				return;
			}
			node = node->next;
		} while (node != NULL);
	}
}

// Address: 0x000C5910
// Status: matching
void CFlock::Exec1Default() {
	if (this->walker != NULL) {
		this->walker->LateUpdate_MAYBE();
	}
	if (this->flockState_MAYBE != NULL) {
		this->flockState_MAYBE->Exec1();
	}
}

// Address: 0x000C5940
// Status: matching
void CFlock::DrawListDefault(unsigned phase) {
	if (this->walker != NULL) {
		this->walker->Draw(phase);
	}
	if (this->flockState_MAYBE != NULL) {
		this->flockState_MAYBE->DrawList(phase);
	}
}

// Address: 0x000C5970
// Status: matching
void CFlock::DrawListFreezeCam(unsigned phase) {
	if (this->walker != NULL) {
		this->walker->DrawEvent_MAYBE(phase);
	}
	if (this->flockState_MAYBE != NULL) {
		this->flockState_MAYBE->DrawListFreezeCam(phase);
	}
}

// Slot 15: the body that the linker folded into 0x000B3DE0.
inline void CFlock::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000C59A0
// Status: matching
// Whether the player is in the region: a flag (0x800) says yes once; else the
// test of the kind of region.
BOOL CFlock::IsPlayerInRegion() {
	if (this->flags & 0x800) {
		this->flags &= ~0x800;
		return TRUE;
	}
	return (this->*g_regionTests[this->regionKind])(&g_missionPlayer->playerPosition) != 0;
}

// Address: 0x000C59E0
// Status: matching
// Starts the route in the node of the graph that holds the object.
BOOL CFlock::StartRoute() {
	int node = g_graphSearch->FindContainingBox(&this->position.x);
	this->route->node = node;
	this->startNode = node;
	return node >= 0;
}

// Address: 0x000C5A10
// Status: matching
// Updates the route to the node of the graph that holds the target at
// +0xA8: 2 when it is outside the graph, 0 when it is in the node that the
// route starts in, else 1 (the route is made again when the target changed
// the node).
int CFlock::UpdateRoute() {
	int node = g_graphSearch->FindContainingBox(&this->target->x);
	if (node < 0) {
		this->route->node = -1;
		this->targetNode = node;
		return 2;
	}
	if (node == this->startNode) {
		this->route->node = node;
		this->route->kind = 0;
		this->route->point = &g_graphSearch->graph->nodes[node].center;
		this->route->next->node = -1;
		this->targetNode = node;
		return 0;
	}
	if (this->targetNode != node || this->route->node < 0) {
		g_graphSearch->FindRoute(this->route, this->startNode, node);
	}
	this->targetNode = node;
	return 1;
}

// Address: 0x000C5AD0
// Status: matching
// Gives back a number of the objects that the mission counts.
void CFlock::GiveBackCount(int count) {
	CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
	if (manager != NULL) {
		manager->AddToCount(count);
	}
	this->memberCount -= count;
	if (this->memberCount < 0) {
		this->memberCount = 0;
	}
}

// Address: 0x000C5B10
// Status: matching
int CFlock::RunCallback(int event, D3DVECTOR * position) {
	if (this->callback != NULL) {
		return this->callback(event, position);
	}
	return -1;
}

// Address: 0x000C5B40
// Status: matching
void CFlock::PlaySoundAt(int sound, D3DVECTOR * position) {
	g_missionPlayer->MoveRequest(sound, position);
}

// Address: 0x000C5B50
// Status: matching
// A member that ignores this: callers load the owner into ecx.
void CFlock::StopSoundHandle(int * handle) {
	if (*handle >= 0) {
		StopSound(*handle);
		*handle = -1;
	}
}

// Address: 0x000C5B70
// Status: matching
// A member that ignores this: callers load the owner into ecx.
BOOL CFlock::IsSoundHandlePlaying(int handle) {
	if (handle >= 0) {
		return IsSoundPlaying(handle);
	}
	return FALSE;
}

// Address: 0x000C5B90
// Status: matching
// Whether a point is inside the quadrilateral of the region (four corners of
// three floats each, turned by the heading of the object around the object):
// the three cross products of the corners seen from the point (the Y of the
// product) of one of its two triangles all have one sign.
BOOL CFlock::IsInQuadRegion(D3DVECTOR * point) {
	MissionRegion * region = this->region;
	D3DVECTOR corners[3];
	D3DVECTOR products[3];
	D3DVECTOR transformed[4];
	corners[2].y = 0.0f;
	corners[1].y = 0.0f;
	corners[0].y = 0.0f;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->angles.y);
	TransformVertex(&transformed[0].x, &region->corners[0].x);
	TransformVertex(&transformed[1].x, &region->corners[1].x);
	TransformVertex(&transformed[2].x, &region->corners[2].x);
	TransformVertex(&transformed[3].x, &region->corners[3].x);
	PopMatrix();
	corners[0].x = transformed[0].x - point->x;
	corners[0].z = transformed[0].z - point->z;
	corners[1].x = transformed[1].x - point->x;
	corners[1].z = transformed[1].z - point->z;
	corners[2].x = transformed[2].x - point->x;
	corners[2].z = transformed[2].z - point->z;
	vVecProd(&products[0], &corners[0], &corners[1]);
	vVecProd(&products[2], &corners[1], &corners[2]);
	vVecProd(&products[1], &corners[2], &corners[0]);
	if ((products[0].y >= 0.0f && products[2].y >= 0.0f && products[1].y >= 0.0f)
	 || (products[0].y <= 0.0f && products[2].y <= 0.0f && products[1].y <= 0.0f)) {
		return TRUE;
	}
	corners[0].x = transformed[3].x - point->x;
	corners[0].z = transformed[3].z - point->z;
	vVecProd(&products[0], &corners[0], &corners[1]);
	vVecProd(&products[1], &corners[2], &corners[0]);
	if ((products[0].y >= 0.0f && products[2].y >= 0.0f && products[1].y >= 0.0f)
	 || (products[0].y <= 0.0f && products[2].y <= 0.0f && products[1].y <= 0.0f)) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x000C5DB0
// Status: matching
// Whether a point is in the circle of the region (its radius is the second
// float) and no further from the heading of the object than the angle in the
// first word.
BOOL CFlock::IsInSectorRegion(D3DVECTOR * point) {
	MissionRegion * region = this->region;
	D3DVECTOR direction;
	D3DVECTOR delta;
	delta.x = point->x - this->position.x;
	delta.y = 0.0f;
	delta.z = point->z - this->position.z;
	if (delta.z * delta.z + delta.x * delta.x > region->sector.radius * region->sector.radius) {
		return FALSE;
	}
	g_missionGeometry->DirectionFromAngles(&this->angles.x, &direction.x);
	return region->sector.angle >= g_missionGeometry->AngleBetween(&delta, &direction);
}

// Address: 0x000C5E50
// Status: matching
// Whether a point is in the circle of the region around the object.
BOOL CFlock::IsInCircleRegion(D3DVECTOR * point) {
	MissionRegion * region = this->region;
	float dx = point->x - this->position.x;
	float dz = point->z - this->position.z;
	if (dz * dz + dx * dx > region->radius * region->radius) {
		return FALSE;
	}
	return TRUE;
}

// Address: 0x000C5EA0
// Status: matching
// Makes a ring of count steps of a route, all ending the route (-1).
RouteStep * CFlock::MakeStepRing(int count) {
	RouteStep * first = (RouteStep *)operator new(count * sizeof(RouteStep));   // port: count << 4, the x86's 16 bytes a step
	UINT remaining = count - 1;
	RouteStep * step = first;
	for (UINT i = remaining; i > 0; i--) {
		step->node = -1;
		step->next = step + 1;
		step++;
	}
	step->node = -1;
	step->next = first;
	return first;
}

// Address: 0x000C5EE0
// Status: matching
// The crossing of the lines through two segments (x = z-slope intersection). VC7 threads the two jumps of the
// first test through the repeated test of slopeA, so the blocks of slopeA == 0 and slopeB == 0 are reached
// directly and follow the general case. The intercept and z are written in each arm.
// A member function that does not use this: it pops its arguments like __stdcall, and the callers keep this in ecx for the call,
// which is what pushes their second lea into edx and the store of point->z ahead of the pushes.
BOOL CFlock::IntersectLines(D3DVECTOR * out, float * a, float * b) {
	float slopeB;
	float slopeA;
	float dxA = a[3] - a[0];
	if (dxA == 0.0f) {
		slopeA = 0.0f;
		out->x = a[0];
	} else {
		slopeA = (a[5] - a[2]) / dxA;
	}
	float dxB = b[3] - b[0];
	if (dxB == 0.0f) {
		slopeB = 0.0f;
		out->x = b[0];
	} else {
		slopeB = (b[5] - b[2]) / dxB;
	}
	if (FAbs(slopeA) == FAbs(slopeB)) {
		return FALSE;
	}
	if (dxA == 0.0f) {
		out->z = slopeB * out->x + (b[2] - slopeB * b[0]);
		return TRUE;
	}
	if (dxB == 0.0f) {
		out->z = slopeA * out->x + (a[2] - slopeA * a[0]);
		return TRUE;
	}
	if (slopeA != 0.0f && slopeB != 0.0f) {
		float interceptA = a[2] - slopeA * a[0];
		float x = ((b[2] - slopeB * b[0]) - interceptA) / (slopeA - slopeB);
		out->x = x;
		out->z = x * slopeA + interceptA;
		return TRUE;
	} else if (slopeA == 0.0f) {
		float interceptB = b[2] - slopeB * b[0];
		float z = a[2];
		out->z = z;
		out->x = (z - interceptB) / slopeB;
		return TRUE;
	} else {
		float interceptA = a[2] - slopeA * a[0];
		float z = b[2];
		out->z = z;
		out->x = (z - interceptA) / slopeA;
		return TRUE;
	}
}

// Address: 0x000C6090
// Status: matching
// Makes the node the next of prev, or the first of the path of the owner.
void CPathNode::AddToPath(CPathNode * prev, CFlock * owner, DWORD index) {
	this->index_MAYBE = index;
	this->owner = owner;
	this->next = NULL;
	this->prev = prev;
	if (prev != NULL) {
		prev->next = this;
	} else {
		owner->first = this;
	}
}

// Address: 0x000C60C0
// Status: matching
// Takes the node out of the path of the owner and gives back its count.
void CPathNode::RemoveFromPath() {
	if (this->prev != NULL) {
		this->prev->next = this->next;
		if (this->next != NULL) {
			this->next->prev = this->prev;
		}
	} else {
		this->owner->first = this->next;
		if (this->next != NULL) {
			this->next->prev = NULL;
		}
	}
	CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
	if (manager != NULL) {
		manager->AddToCount(1);
	}
	this->owner->memberCount--;
	if (this->owner->memberCount <= 0) {
		this->owner->flags |= 0x2020;
		this->owner->memberCount = 0;
	}
}

// Address: 0x000C6150
// Status: matching
// Frees the state machines and the route, gives back the count, takes the
// object out of the chain of its kind of the list of the player-tracking state.
CFlock::~CFlock() {
	if (this->flockState_MAYBE != NULL) {
		delete this->flockState_MAYBE;
		this->flockState_MAYBE = NULL;
	}
	if (this->walker != NULL) {
		delete this->walker;
		this->walker = NULL;
	}
	if (this->routeBuffer != 0) {
		delete this->routeBuffer;
		this->routeBuffer = NULL;
	}
	UINT count = this->memberCount;
	if (count > 0) {
		CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
		if (manager != NULL) {
			manager->AddToCount(count);
		}
		this->memberCount -= count;
		if (this->memberCount < 0) {
			this->memberCount = 0;
		}
	}
	if (this->chainNext != NULL) {
		this->chainNext->chainPrev = this->chainPrev;
		this->chainNext->target = &g_missionPlayer->playerPosition;
	}
	if (this->chainPrev != NULL) {
		this->chainPrev->chainNext = this->chainNext;
	}
	if (g_missionPlayer != NULL) {
		MissionObjectNode ** link = &g_missionPlayer->lists[this->kind];
		MissionObjectNode * node = *link;
		if (node != NULL) {
			if (node->object == this) {
				*link = node->next;
				delete node;
			} else {
				MissionObjectNode * previous = node;
				for (node = node->next; node != NULL; node = node->next) {
					if (node->object == this) {
						previous->next = node->next;
						delete node;
						break;
					}
					previous = node;
				}
			}
		}
	}
}

// Address: 0x000C62B0
// Status: matching
// Whether the movement of the player in the last frame (from the previous
// position to the point) crossed the segment of the region (its first two
// points, in the XZ plane), in either direction.
BOOL CFlock::HasCrossedRegion(D3DVECTOR * point) {
	D3DVECTOR crossing;
	D3DVECTOR movement[2];
	movement[0] = g_missionPlayer->prevPosition;
	movement[1] = *point;
	MissionRegion * region = this->region;
	if (this->IntersectLines(&crossing, &movement[0].x, &region->segment[0].x)) {
		if (region->segment[0].x < region->segment[1].x) {
			if (crossing.x < region->segment[0].x) {
				return FALSE;
			}
			if (region->segment[1].x < crossing.x) {
				return FALSE;
			}
		} else {
			if (crossing.x < region->segment[1].x) {
				return FALSE;
			}
			if (region->segment[0].x < crossing.x) {
				return FALSE;
			}
		}
		if (region->segment[0].z < region->segment[1].z) {
			if (crossing.z < region->segment[0].z) {
				return FALSE;
			}
			if (region->segment[1].z < crossing.z) {
				return FALSE;
			}
		} else {
			if (crossing.z < region->segment[1].z) {
				return FALSE;
			}
			if (region->segment[0].z < crossing.z) {
				return FALSE;
			}
		}
		if (movement[0].x < movement[1].x) {
			if (crossing.x < movement[0].x) {
				return FALSE;
			}
			if (movement[1].x < crossing.x) {
				return FALSE;
			}
		} else {
			if (crossing.x < movement[1].x) {
				return FALSE;
			}
			if (movement[0].x < crossing.x) {
				return FALSE;
			}
		}
		if (movement[0].z < movement[1].z) {
			if (crossing.z < movement[0].z) {
				return FALSE;
			}
			if (movement[1].z < crossing.z) {
				return FALSE;
			}
		} else {
			if (crossing.z < movement[1].z) {
				return FALSE;
			}
			if (movement[0].z < crossing.z) {
				return FALSE;
			}
		}
		return TRUE;
	}
	return FALSE;
}

// Address: 0x000C6460
// Status: matching
// Whether the movement of the player in the last frame crossed the segment of
// the region as C62B0 does, and the product of the directions of the segment
// and the movement is not negative: only in one direction.
BOOL CFlock::HasCrossedRegionOneWay(D3DVECTOR * point) {
	D3DVECTOR crossing;
	D3DVECTOR movementDirection;
	D3DVECTOR regionDirection;
	D3DVECTOR product;
	D3DVECTOR movement[2];
	movement[0] = g_missionPlayer->prevPosition;
	movement[1] = *point;
	MissionRegion * region = this->region;
	if (!this->IntersectLines(&crossing, &movement[0].x, &region->segment[0].x)) {
		return FALSE;
	}
	if (region->segment[0].x < region->segment[1].x) {
		if (crossing.x < region->segment[0].x) {
			return FALSE;
		}
		if (region->segment[1].x < crossing.x) {
			return FALSE;
		}
	} else {
		if (crossing.x < region->segment[1].x) {
			return FALSE;
		}
		if (region->segment[0].x < crossing.x) {
			return FALSE;
		}
	}
	if (region->segment[0].z < region->segment[1].z) {
		if (crossing.z < region->segment[0].z) {
			return FALSE;
		}
		if (region->segment[1].z < crossing.z) {
			return FALSE;
		}
	} else {
		if (crossing.z < region->segment[1].z) {
			return FALSE;
		}
		if (region->segment[0].z < crossing.z) {
			return FALSE;
		}
	}
	if (movement[0].x < movement[1].x) {
		if (crossing.x < movement[0].x) {
			return FALSE;
		}
		if (movement[1].x < crossing.x) {
			return FALSE;
		}
	} else {
		if (crossing.x < movement[1].x) {
			return FALSE;
		}
		if (movement[0].x < crossing.x) {
			return FALSE;
		}
	}
	if (movement[0].z < movement[1].z) {
		if (crossing.z < movement[0].z) {
			return FALSE;
		}
		if (movement[1].z < crossing.z) {
			return FALSE;
		}
	} else {
		if (crossing.z < movement[1].z) {
			return FALSE;
		}
		if (movement[0].z < crossing.z) {
			return FALSE;
		}
	}
	regionDirection.x = region->segment[1].x - region->segment[0].x;
	regionDirection.y = 0.0f;
	regionDirection.z = region->segment[1].z - region->segment[0].z;
	movementDirection.x = movement[1].x - movement[0].x;
	movementDirection.y = 0.0f;
	movementDirection.z = movement[1].z - movement[0].z;
	vVecProd(&product, &regionDirection, &movementDirection);
	if (product.y >= 0.0f) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x000C6670
// Status: matching
// CFlock::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00216214
RegionTest g_regionTests[5] = {
	&CFlock::IsInQuadRegion,
	&CFlock::IsInSectorRegion,
	&CFlock::HasCrossedRegion,
	&CFlock::HasCrossedRegionOneWay,
	&CFlock::IsInCircleRegion
};

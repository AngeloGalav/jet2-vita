/* JSRF Decompilation: JSRF/Actor/CCarGroup.cpp
Object 0x000B3E10-0x000B4FCA: the action CCarGroup (vtable 0x001CD8C8,
the parent of the cars CTrackCar).
*/

#include "CCarGroup.hpp"
#include "../Files/Files.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"

// The body's roll goes by whether the heading changed over a frame, and by how much. A car moved every tick takes the
// heading of the frame before from beside it (its heading does not change every tick, and the roll's whole units
// would be lost tick by tick), and rolls once a frame.
static BOOL RollHeading(CTrackCar * child, int * heading) {
	if (g_step == 1.0f) {
		return TRUE;
	}
	if (!g_frame) {
		return FALSE;
	}
	float * last = TickRest(child, 8);
	if (!(child->flags & 0x4000000)) {
		*heading = (int)*last;
	}
	*last = (float)child->angles[1];
	return TRUE;
}

// Address: 0x000B3E10
// Status: matching
// Binary search of the points of a track for the one whose distance range holds
// `distance`, between the points first and last (-1: none). One result and one
// return: every outcome is assigned to `result` (VC7 keeps the -1 in edi and
// copies it at the shared exit, as the original). The repeated conversions of
// table[first] and table[last] are CSEs (the first stays on the x87 stack).
// Returning the second search directly makes VC7 turn it into a loop; early
// returns or a pointer local for table[first] change the registers.
int CCarGroup::FindTrackSegment(CarTrackPoint * table, float distance, UINT first, UINT last) {
	int result = -1;
	if ((float)table[first].distance <= distance && distance <= (float)table[last].distance) {
		if ((float)table[first].distance <= distance && distance < (float)table[first + 1].distance) {
			result = first;
		} else if (distance >= (float)table[last].distance) {
			result = last;
		} else {
			int mid = rint((float)first + (float)(last - first) * 0.5f);
			result = this->FindTrackSegment(table, distance, first + 1, mid);
			if (result == -1) {
				result = this->FindTrackSegment(table, distance, mid, last);
			}
		}
	}
	return result;
}

// Address: 0x000B3F40
// Status: matching
int CCarGroup::IsBlockedByCar(CTrackCar * child) {
	UINT found;
	for (UINT i = 0; i < 10; i++) {
		if (this->cars[i] != 0) {
			CActBase * car = g_lpActMan->GetAction(this->cars[i]);
			if (car != NULL && car->m_ActID == child->m_ActID) {
				found = i;
				break;
			}
		}
	}
	for (UINT i = 0; i < 10; i++) {
		if (this->cars[i] != 0) {
			CActBase * car = g_lpActMan->GetAction(this->cars[i]);
			if (car != NULL && car->m_ActID != child->m_ActID) {
				float gap = ((CTrackCar *)car)->distance - child->distance;
				if (gap > 0.0f && gap <= child->lookAhead * 3.5) {
					return 1;
				}
				if (gap == 0.0f && found > i) {
					return 1;
				}
			}
		}
	}
	return 0;
}

// Address: 0x000B4000
// Status: matching
void CCarGroup::MakeTrackCurves() {
	for (int i = 0; i < 2; i++) {
		if (this->tracks[i] != NULL) {
			D3DVECTOR4 * copy = (D3DVECTOR4 *)AllocAligned16(this->tracks[i]->entryCount << 4);
			CarTrackPoint * source = this->points[i];
			this->pointCopies[i] = copy;
			for (UINT j = 0; j < this->tracks[i]->entryCount; j++) {
				copy[j].x = source[j].position.x;
				copy[j].y = source[j].position.y;
				copy[j].z = source[j].position.z;
			}
			MakeLinearCurve(copy, 0x10, this->tracks[i]->entryCount, &this->curves[i]);
		}
	}
}

// Address: 0x000B4090
// Status: matching
void CCarGroup::DeleteCarByActID(eACTID ActID) {
	for (int i = 0; i < 10; i++) {
		if (this->cars[i] == ActID) {
			CActBase * car = g_lpActMan->GetAction(ActID);
			if (car != NULL) {
				car->SetDelete(car);
				car->SetDeleteChild(car->m_lpChild);
				this->cars[i] = (eACTID)0;
				this->carCount--;
			}
			return;
		}
	}
}

// Address: 0x000B40F0
// Status: matching
void CCarGroup::DeleteAllCars() {
	for (int i = 0; i < 10; i++) {
		this->DeleteCar(i);
	}
}

// Address: 0x000B4150
// Status: matching
int CCarGroup::AddCar(UINT flags, UINT id, float startDistance, float speed) {
	if (this->carCount > 10) {
		return 0;
	}
	int slot = this->FindFreeCar();
	if (slot == -1) {
		return 0;
	}
	UINT index = id & 0x3FF;
	CarSpec * table = (CarSpec *)FileGet(eFILETYPE_CAROBJ, this->fileIndex, 7, 1);
	CarSpec carSpec = table[index];
	carSpec.flags |= flags;
	carSpec.speed = speed;
	int actId = g_lpActMan->GetFreeActionID(eACTID_CARGROUP_MIN, eACTID_CARGROUP_MAX);
	new CTrackCar(this, (eACTID)actId, (eACTFLAG)0x200100, &carSpec, startDistance);
	this->cars[slot] = (eACTID)actId;
	this->carCount++;
	return actId;
}

// Address: 0x000B4290
// Status: matching
void CCarGroup::SpawnGroupCars(int replaceCars) {
	if (replaceCars != 0) {
		this->DeleteAllCars();
	}
	for (int n = 0; n < 10; n++) {
		if (this->group.carIds[n] != -1) {
			int slot = this->FindFreeCar();
			if (slot != -1) {
				int actId = g_lpActMan->GetFreeActionID(eACTID_CARGROUP_MIN, eACTID_CARGROUP_MAX);
				this->AddCar(0, this->group.carIds[n], this->group.carSpeeds[n], 1.0f);
				this->cars[slot] = (eACTID)actId;
				this->carCount++;
			}
		}
	}
}

// Address: 0x000B4330
// Status: matching
CCarGroup::CCarGroup(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, CarGroupSpec * spec, int makeCars)
	: CActBase(lpParent, ActID, Flags) {
	if (spec != NULL) {
		this->carCount = 0;
		this->flags = 0;
		for (int i = 0; i < 2; i++) {
			this->tracks[i] = NULL;
			this->pointCopies[i] = NULL;
			this->curves[i] = NULL;
			this->extraCurves_MAYBE[i] = NULL;
			this->extraBuffers_MAYBE[i] = NULL;
		}
		for (int i = 0; i < 10; i++) {
			this->cars[i] = (eACTID)0;
		}
		this->spec = *spec;
		UINT id = this->spec.id;
		UINT file = id >> 10;
		if (file < 5) {
			this->fileIndex = file + 1;
		} else {
			this->fileIndex = 0;
		}
		UINT entry = id - (file << 10);
		CarGroupRecord * table = (CarGroupRecord *)FileGet(eFILETYPE_CAROBJ, this->fileIndex, 7, 0);
		this->group = table[entry];
		for (int i = 0; i < 2; i++) {
			if (this->group.trackKeys[i] != -1) {
				this->tracks[i] = (CarTrack *)FileGet(eFILETYPE_CAROBJ, this->fileIndex, 0, this->group.trackKeys[i]);
				this->points[i] = (CarTrackPoint *)(this->tracks[i] + 1);
			}
		}
		if (this->tracks[0] == NULL) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
			this->flags |= 0x80000000;
		} else {
			this->MakeTrackCurves();
			if (makeCars == 1) {
				this->SpawnGroupCars(1);
			}
		}
	}
}

// Address: 0x000B46B0
// Status: matching
// CCarGroup::`scalar_deleting_destructor', generated with the vtable
// by the constructor.

// Address: 0x000B46D0
// Status: matching
void CCarGroup::PointOnTrackAt_MAYBE(int lane, float distance, D3DVECTOR * out) {
	this->PointOnTrack(lane, distance, out);
}

// Reads a member into the x87 stack first, which VC7 would otherwise order by its numbering of the reads before the
// sum (MoveAlongTrack).
// Quality: stand-in (a volatile read where the original reads or stores something more before the first call, or
// renumbers through a construct without code; plain or parenthesised reads load lookAhead first)
static inline float readFloat(float & x) { return *(volatile float *)&x; }

// Address: 0x000B46E0
// Status: matching
// The two arguments of the heading are in parentheses: without them the store of angles[1] comes ahead of the
// compare of b.y with a.y (a scheduler tie the parentheses turn). The first distance is read through readFloat
// (above): the two sums distance + lookAhead load distance first in the original, and VC7 orders them by its
// numbering of the reads before the sum: two extra member stores or four or eight extra copies before the first
// call flip it, dead reads, declarations and union, sub-struct or pointer paths do not.
// Moves a car along the track: its position is the middle of the track points
// at its distance and one step ahead, the step changes by 0.2 a frame to keep
// the points length apart, and the heading and the turn angles follow.
void CCarGroup::MoveAlongTrack(CTrackCar * child) {
	D3DVECTOR a;
	D3DVECTOR b;
	D3DVECTOR d;
	this->PointOnTrack(child->lane, child->distance, &a);
	if (child->lookAhead == 0.0f) {
		child->lookAhead = 1.0f;
	}
	this->PointOnTrack(child->lane, readFloat(child->distance) + child->lookAhead, &b);
	d.x = b.x - a.x;
	d.y = b.y - a.y;
	d.z = b.z - a.z;
	float length = vNorm(&d);
	if (length < child->length) {
		child->lookAhead = child->lookAhead + 0.2f * g_step;
		this->PointOnTrack(child->lane, child->lookAhead + child->distance, &b);
		d.x = b.x - a.x;
		d.y = b.y - a.y;
		d.z = b.z - a.z;
		vNorm(&d);
	} else if (FAbs(length - child->length) >= 1.0f && length > child->length) {
		child->lookAhead = child->lookAhead - 0.2f * g_step;
		if (child->lookAhead < 0.0f) {
			child->lookAhead = 0.0f;
		}
		this->PointOnTrack(child->lane, child->lookAhead + readFloat(child->distance), &b);
		d.x = b.x - a.x;
		d.y = b.y - a.y;
		d.z = b.z - a.z;
		vNorm(&d);
	}
	int heading = child->angles[1];
	child->position.x = (a.x + b.x) * 0.5f;
	child->position.y = (a.y + b.y) * 0.5f;
	child->position.z = (a.z + b.z) * 0.5f;
	child->angles[1] = ATan((d.x * -1.0f), (d.z * -1.0f));
	if (b.y != a.y) {
		child->angles[0] = ATan(b.y - a.y, child->length);
	}
	if (child->flags & 0x4000000) {
		heading = child->angles[1];
	}
	if (RollHeading(child, &heading)) {
		if (heading == child->angles[1]) {
			if (child->partAngles[1][2] > 0) {
				child->partAngles[1][2] -= (int)(child->spec.speed * 182.04445f);
				if (child->partAngles[1][2] <= 0) {
					child->partAngles[1][2] = 0;
				}
			} else if (child->partAngles[1][2] < 0) {
				child->partAngles[1][2] -= (int)(child->spec.speed * -182.04445f);
				if (child->partAngles[1][2] >= 0) {
					child->partAngles[1][2] = 0;
				}
			}
		} else {
			float degrees = (float)(heading - child->angles[1]) * 0.0054931640625f;
			degrees = degrees * 0.008333334f;
			child->partAngles[1][2] += (int)(degrees * (child->spec.speed * 0.75f) * 182.04445f);
		}
	}
	this->PointOnTrack(child->lane, child->lookAhead * 3.0f + child->distance, &b);
	d.x = b.x - child->position.x;
	d.y = b.y - child->position.y;
	d.z = b.z - child->position.z;
	child->partAngles[0][1] = ATan(d.x * -1.0f, d.z * -1.0f) - child->angles[1];
	child->position.x = this->spec.position.x + child->position.x;
	child->position.y = this->spec.position.y + child->position.y;
	child->position.z = this->spec.position.z + child->position.z;
}

// out = from * (1 - t) + to * t. Not a function of the original image: VC7
// expands it at every call. The parentheses give the `to` product the weight
// that makes VC7 evaluate it first, as the original does.
inline void BlendVector(D3DVECTOR * out, D3DVECTOR * from, D3DVECTOR * to, float t) {
	out->x = (to->x * t) + (1.0f - t) * from->x;
	out->y = (to->y * t) + (1.0f - t) * from->y;
	out->z = (to->z * t) + (1.0f - t) * from->z;
}

// Address: 0x000B4A70
// Status: matching
// The arguments of the heading are in parentheses, as in MoveAlongTrack. The same steps as MoveAlongTrack
// on two lanes, blended by rearBlend (here) and frontBlend (one step ahead).
// What the original needed: the two lanes' points as one array (its 24-byte
// slot sorts after the 12-byte vectors), one `fade` reused for both blends,
// the last call reading the lane from the car again (lane stays in ebx, the
// other lane in ebp), and the blends through BlendVector (with all four written
// out in place, VC7 loads b before a in the position sums and swaps the rest
// products). VC7 expands three calls of its size here and calls the fourth, so
// the fourth is written out. Neutral spellings (locals, compound assignments, declaration
// places) leave the swap in place.
// Scheduler trace: after the call the ready list has fld (priority 47104), the store (8192) and add esp (5120), all at
// cycle 33; the store pairs with the fld and the fcomp is ready only at 35. So the original's store is ready later than ours, or
// the fcomp earlier, though every operand is the same. Writing the store in both arms gets the order but copies eax to ecx.
void CCarGroup::MoveAlongBlendedTrack(CTrackCar * child) {
	float fade = child->rearBlend;
	int lane = child->lane;
	int other = (lane == 0);
	D3DVECTOR p[2];
	D3DVECTOR a;
	D3DVECTOR b;
	D3DVECTOR d;
	if (fade >= 1.0f) {
		fade = 1.0f;
	}
	this->PointOnTrack(lane, child->distance, &p[0]);
	this->PointOnTrack(other, child->distance, &p[1]);
	BlendVector(&a, &p[0], &p[1], fade);
	fade = child->frontBlend;
	if (fade >= 1.0f) {
		fade = 1.0f;
	}
	this->PointOnTrack(lane, child->lookAhead + child->distance, &p[0]);
	this->PointOnTrack(other, child->lookAhead + child->distance, &p[1]);
	BlendVector(&b, &p[0], &p[1], fade);
	d.x = b.x - a.x;
	d.y = b.y - a.y;
	d.z = b.z - a.z;
	float length = vNorm(&d);
	if (length < child->length) {
		child->lookAhead = child->lookAhead + 0.2f * g_step;
		this->PointOnTrack(lane, child->lookAhead + child->distance, &p[0]);
		this->PointOnTrack(other, child->lookAhead + child->distance, &p[1]);
		BlendVector(&b, &p[0], &p[1], fade);
		d.x = b.x - a.x;
		d.y = b.y - a.y;
		d.z = b.z - a.z;
	} else if (FAbs(length - child->length) >= 1.0f && length > child->length) {
		child->lookAhead = child->lookAhead - 0.2f * g_step;
		if (child->lookAhead < 0.0f) {
			child->lookAhead = 0.0f;
		}
		this->PointOnTrack(lane, child->lookAhead + child->distance, &p[0]);
		this->PointOnTrack(other, child->lookAhead + child->distance, &p[1]);
		b.x = (p[1].x * fade) + (1.0f - fade) * p[0].x;
		b.y = (p[1].y * fade) + (1.0f - fade) * p[0].y;
		b.z = (p[1].z * fade) + (1.0f - fade) * p[0].z;
		d.x = b.x - a.x;
		d.y = b.y - a.y;
		d.z = b.z - a.z;
		vNorm(&d);
	}
	int heading = child->angles[1];
	child->position.x = (a.x + b.x) * 0.5f;
	child->position.y = (a.y + b.y) * 0.5f;
	child->position.z = (a.z + b.z) * 0.5f;
	child->angles[1] = ATan((d.x * -1.0f), (d.z * -1.0f));
	if (b.y != a.y) {
		child->angles[0] = ATan(b.y - a.y, child->length);
	}
	if (child->flags & 0x4000000) {
		heading = child->angles[1];
	}
	if (RollHeading(child, &heading)) {
		if (heading == child->angles[1]) {
			if (child->partAngles[1][2] > 0) {
				child->partAngles[1][2] -= (int)(child->spec.speed * 182.04445f);
				if (child->partAngles[1][2] <= 0) {
					child->partAngles[1][2] = 0;
				}
			} else if (child->partAngles[1][2] < 0) {
				child->partAngles[1][2] -= (int)(child->spec.speed * -182.04445f);
				if (child->partAngles[1][2] >= 0) {
					child->partAngles[1][2] = 0;
				}
			}
		} else {
			float degrees = (float)(heading - child->angles[1]) * 0.0054931640625f;
			degrees = degrees * 0.008333334f;
			child->partAngles[1][2] += (int)(degrees * (child->spec.speed * 0.75f) * 182.04445f);
		}
	}
	this->PointOnTrack(child->lane, child->lookAhead * 3.0f + child->distance, &b);
	d.x = b.x - child->position.x;
	d.y = b.y - child->position.y;
	d.z = b.z - child->position.z;
	child->partAngles[0][1] = ATan(d.x * -1.0f, d.z * -1.0f) - child->angles[1];
	child->position.x = this->spec.position.x + child->position.x;
	child->position.y = this->spec.position.y + child->position.y;
	child->position.z = this->spec.position.z + child->position.z;
}

// Address: 0x000B4490
// Status: matching
CCarGroup::~CCarGroup() {
	for (int i = 0; i < 10; i++) {
		this->DeleteCar(i);
	}
	CStageObjectManager * action = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (action != NULL) {
		action->ForgetAction(this->m_ActID);
	}
	for (int i = 0; i < 2; i++) {
		if (this->extraCurves_MAYBE[i] != NULL) {
			this->extraCurves_MAYBE[i]->Release();
		}
		if (this->extraBuffers_MAYBE[i] != NULL) {
			operator delete(this->extraBuffers_MAYBE[i]);
		}
		if (this->curves[i] != NULL) {
			this->curves[i]->Release();
			this->curves[i] = NULL;
		}
		if (this->pointCopies[i] != NULL) {
			FreeAligned16(this->pointCopies[i]);
			this->pointCopies[i] = NULL;
		}
	}
}

// Address: 0x000B45A0
// Status: matching
void CCarGroup::PointOnTrack(int lane, float distance, D3DVECTOR * out) {
	CarTrack * track = this->tracks[lane];
	CarTrackPoint * table = this->points[lane];
	float last = (float)track->length - 1.0f;
	if (distance > last) {
		distance = last;
	}
	int segment = this->FindTrackSegment(table, distance, 0, track->entryCount - 1);
	float t = (distance - (float)table[segment].distance) / (float)(table[segment + 1].distance - table[segment].distance);
	if (t > 1.0f) {
		t = 1.0f;
	} else if (t < 0.0f) {
		t = 0.0f;
	}
	__declspec(align(16)) D3DVECTOR point;
	this->curves[lane]->SelectSegment(segment);
	this->curves[lane]->InterpolateSegment((float *)&point, t);
	out->x = point.x;
	out->y = point.y;
	out->z = point.z;
}

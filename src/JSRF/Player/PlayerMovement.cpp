/* JSRF Decompilation: JSRF/Player/PlayerMovement.cpp
CPlayer methods 0x0008E130-0x0009063F.
*/

#include "PlayerMovement.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "PlayerTick.hpp"

// Address: 0x0008E130
// Status: matching
int CPlayer::FindDeepestContactType1(int * side, float * length) {
	float depth = 0.0f;
	float longest = 0.0f;
	ColliderResult * deepest = NULL;
	int result = 3;
	ColliderResult * contact;
	for (contact = this->sphereQuery.results; contact != NULL; contact = contact->next) {
		if (contact->otherType == 1) {
			if (contact->depth > depth) {
				depth = contact->depth;
				deepest = contact;
			}
			float n = vNorm(&contact->otherOffset);
			if (n > longest) {
				longest = n;
			}
		}
	}
	if (deepest != NULL) {
		*side = FlyingContactAnimation(deepest);
		*length = vNorm(&deepest->otherOffset);
		if (deepest->otherVariant_MAYBE == 1) {
			result = 2;
		}
	} else {
		*side = 0;
		*length = 0.0f;
	}
	return this->invulnerableTimer > 0 ? 0 : result;
}

// Address: 0x0008E200
// Status: matching
int CPlayer::FindDeepestContactType4(int * side, float * length) {
	float depth = 0.0f;
	float longest = 0.0f;
	ColliderResult * deepest = NULL;
	ColliderResult * contact;
	for (contact = this->sphereQuery.results; contact != NULL; contact = contact->next) {
		if (contact->otherType == 4) {
			if (contact->depth > depth) {
				depth = contact->depth;
				deepest = contact;
			}
			float n = vNorm(&contact->otherOffset);
			if (n > longest) {
				longest = n;
			}
		}
	}
	if (deepest != NULL) {
		*side = FlyingContactAnimation(deepest);
		*length = vNorm(&deepest->otherOffset);
	} else {
		*side = 0;
		*length = 0.0f;
	}
	return 4;
}

// Address: 0x0008E2C0
// Status: matching
int CPlayer::FindDeepestContactType5(int * side, float * length) {
	float depth = 0.0f;
	float longest = 0.0f;
	ColliderResult * deepest = NULL;
	ColliderResult * contact;
	for (contact = this->sphereQuery.results; contact != NULL; contact = contact->next) {
		if (contact->otherType == 5) {
			if (contact->depth > depth) {
				depth = contact->depth;
				deepest = contact;
			}
			float n = vNorm(&contact->otherOffset);
			if (n > longest) {
				longest = n;
			}
		}
	}
	if (deepest != NULL) {
		*side = FlyingContactAnimation(deepest);
		*length = vNorm(&deepest->otherOffset);
	} else {
		*side = 0;
		*length = 0.0f;
	}
	return 11;
}

// Address: 0x0008E380
// Status: matching
int CPlayer::FindDeepestContactType9(int * side, float * length) {
	float depth = 0.0f;
	ColliderResult * deepest = NULL;
	ColliderResult * contact;
	for (contact = this->sphereQuery.results; contact != NULL; contact = contact->next) {
		if (contact->otherType == 9) {
			if (depth < contact->depth) {
				deepest = contact;
				depth = contact->depth;
			}
		}
	}
	if (deepest != NULL) {
		*side = FlyingContactAnimation(deepest);
		*length = vNorm(&deepest->otherOffset);
	} else {
		*side = 0;
		*length = 0.0f;
	}
	return 5;
}

// Address: 0x0008E400
// Status: matching
int CPlayer::FindDeepestContactType6(int * side, float * length) {
	float depth = 0.0f;
	ColliderResult * deepest = NULL;
	ColliderResult * contact;
	for (contact = this->sphereQuery.results; contact != NULL; contact = contact->next) {
		if (contact->otherType == 6) {
			if (depth < contact->depth) {
				deepest = contact;
				depth = contact->depth;
			}
		}
	}
	if (deepest != NULL) {
		*side = FlyingContactAnimation(deepest);
		*length = vNorm(&deepest->otherOffset);
	} else {
		*side = 0;
		*length = 0.0f;
	}
	return 6;
}

// Address: 0x0008E480
// Status: matching
int CPlayer::FindDeepestContactType7(int * side, float * length) {
	float depth = 0.0f;
	ColliderResult * deepest = NULL;
	ColliderResult * contact;
	for (contact = this->sphereQuery.results; contact != NULL; contact = contact->next) {
		if (contact->otherType == 7) {
			if (depth < contact->depth) {
				deepest = contact;
				depth = contact->depth;
			}
		}
	}
	if (deepest != NULL) {
		*side = FlyingContactAnimation(deepest);
		*length = vNorm(&deepest->otherOffset);
	} else {
		*side = 0;
		*length = 0.0f;
	}
	return this->invulnerableTimer > 0 ? 0 : 7;
}

// Address: 0x0008E510
// Status: matching
int CPlayer::FindDeepestContactType8(int * side, float * length) {
	float depth = 0.0f;
	ColliderResult * deepest = NULL;
	ColliderResult * contact;
	for (contact = this->sphereQuery.results; contact != NULL; contact = contact->next) {
		if (contact->otherType == 8) {
			if (depth < contact->depth) {
				deepest = contact;
				depth = contact->depth;
			}
		}
	}
	if (deepest != NULL) {
		*side = FlyingContactAnimation(deepest);
		*length = vNorm(&deepest->otherOffset);
	} else {
		*side = 0;
		*length = 0.0f;
	}
	return this->invulnerableTimer > 0 ? 0 : 8;
}

// Address: 0x0008E5A0
// Status: matching
// Quality: stand-in (the kind stored through a pointer temporary only to keep the stores in order)
// Takes what the sphere query met: pickups (each id once per frame, at most
// 20), souls, tapes, the ball and the objects of GiveActiveFlag.
// The kind goes through a pointer in the r < 10 branches: VC7 then keeps the stores in order in each arm, where it would
// schedule the 0x10F store first and merge the two above the test. The pointer is a stand-in for that barrier.
void CPlayer::TakePickups() {
	UINT count = 0;
	UINT ids[20];
	ColliderResult * contact;
	for (contact = this->sphereQuery.results; contact != NULL; contact = contact->next) {
		UINT type = contact->otherType;
		switch (type) {
		case 0xE:
		case 0x10:
		case 0x12:
		case 0x14:
		case 0x18: {
			UINT i;
			for (i = 0; i < count; i++) {
				if (ids[i] == contact->otherSubtype) {
					break;
				}
			}
			if (i < count) {
				break;
			}
			ids[count++] = contact->otherSubtype;
			switch (type) {
			case 0x12: {
				GraffitiSoulNode * node = g_graffitiSoulList.FindNode(contact->otherSubtype);
				if (node != NULL) {
					PlayerCamera * cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
					if (cam != NULL) {
						SetWindowValues_MAYBE(cam->textOverlayID_MAYBE, 3, node->soul.soulId_MAYBE, 0, 0);
					}
					createGraffitiSoulCollectView(this, node->soul.soulId_MAYBE);
					new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x16, 0xB);
					this->PlayProfKGotGraffitiSoul();
				}
				break;
			}
			case 0x18:
				createMysteryTapeCollectView(contact->otherSubtype);
				new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x16, 0xB);
				break;
			default:
				switch (contact->otherSubtype & 0xFF) {
				case 0: // yellow can
					this->cans++;
					if (this->cans >= this->cansMax) {
						this->cans = this->cansMax;
					}
					this->PlayCanPickup();
					break;
				case 1: // blue can
					this->cans += 5;
					if (this->cans >= this->cansMax) {
						this->cans = this->cansMax;
					}
					this->PlayCanPickup();
					break;
				case 2: // red cans
				case 3:
					if (this->stamina < this->staminaMax) {
						this->stamina += this->params->canStamina;
						if (this->stamina > this->staminaMax) {
							this->stamina = this->staminaMax;
						}
						new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x13, 0xB);
						this->PlayStaminaPickup();
					}
					break;
				case 5: // vs. item
					if (this->vsItemPicture == 0) {
						this->heldItem = ITEM_NONE;
						PlayerCamera * cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
						if (cam != NULL) {
							FadeWindowPictures(cam->textOverlayID_MAYBE, FALSE);
							this->vsItemPicture = 1;
							MakeWindowThrowOrFall(cam->textOverlayID_MAYBE, 0, 4, 30.0f);
						} else {
							this->vsItemPicture = 0;
						}
						this->heldItem = this->rollVsItem();
						this->itemDelay = 0x78;
						this->PlayVsItemPickup();
						new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x16, 0xB);
					}
					break;
				}
				break;
			}
			break;
		}
		case 0x16:
			if (GiveActiveFlag(this->controllerIndex, this->team, contact->otherSubtype)) {
				this->PlayFlagGet();
				new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x16, 0xB);
			}
			break;
		case 0xC:
			if (g_CarriedBall.PickUp(this->controllerIndex, this->team)) {
				this->heldItem = ITEM_BALL;
				if (this->vsItemPicture != 0) {
					PlayerCamera * cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
					if (cam != NULL) {
						FadeWindowPictures(cam->textOverlayID_MAYBE, TRUE);
					}
					this->vsItemPicture = 0;
				}
				if (contact->otherSubtype == 0 && this->movementState == 1) {
					this->requestedAnimation = 0xC6;
					this->animationLocked = 1;
					this->carryAnimation = 0x10F;
					this->carryFrame = 0;
				} else {
					if (contact->otherSubtype == 1) {
						this->passedBall = TRUE;
					}
					switch (this->FlyingContactAnimation((ColliderResult *)contact)) {
					case 1:
					case 4:
					case 7:
					case 10:
						this->carryAnimation = 0x10B;
						this->carryFrame = 0;
						break;
					case 2:
					case 5:
					case 8:
					case 11:
						this->carryAnimation = 0x10C;
						this->carryFrame = 0;
						break;
					default: {
						UINT r = this->playerRNG(30);
						if (this->movementState == 1 && !this->IsMirrored() && r < 20) {
							this->animationLocked = 1;
							int * state = &this->carryAnimation;
							if (r < 10) {
								this->requestedAnimation = 0xC4;
								*state = 0x10F;
							} else {
								this->requestedAnimation = 0xC5;
								*state = 0x10F;
							}
						} else {
							this->carryAnimation = 0x10A;
						}
						this->carryFrame = 0;
						break;
					}
					}
				}
			}
			break;
		}
		if (count >= 20) {
			break;
		}
	}
}

// Address: 0x0008EAA0
// Status: matching
// Moves the player one step (speedForwards along its heading, plus the push
// out of the stage) and resolves the contacts of the five body points; on a
// contact *angle gets the heading to take (from from, or from the new
// position). Returns 2 when FindRailOrWallAhead keeps the player where it was.
int CPlayer::MoveStep(int * angle, D3DVECTOR * from) {
	int result = 0;
	D3DVECTOR pos;
	int angles[3];
	D3DVECTOR next;
	D3DVECTOR offset;
	D3DVECTOR points[5];
	D3DVECTOR body;
	D3DVECTOR offset2;
	D3DVECTOR moved[5];
	CollisionContact contacts[20];
	// the move of the ground under the player is a frame's: this step takes its share
	D3DVECTOR carried = this->triangleMove;
	carried.x *= g_playerStep;
	carried.z *= g_playerStep;
	if (g_playerStep != 1.0f && !PlayerTickOf(this)->surfaceEveryTick) {
		// an object posed once a 60 Hz frame has moved the whole of its frame's move on the frame's first tick: the
		// rise or drop is followed whole on that tick, as on the Xbox, or the ground probe below, which reaches no
		// further than it did there, loses a platform that descends fast (the skater left it for the air); between
		// frames the object stands still. Along the ground the move is shared by the ticks.
		carried.y = g_playerFrame ? carried.y : 0.0f;
	} else {
		carried.y *= g_playerStep;
	}
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	PushMatrix();
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	TransformVertex(&body.x, &this->somePlayerFile1[0].x);
	PopMatrix();
	SetTranslateTransformedCoord(&carried.x);
	SetTranslateTransformedCoord(&this->stagePushX);
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	TranslateZ(this->speedForwards * g_playerStep);
	TransformVertex(&next.x, NULL);
	PopMatrix();
	this->triangleMove.x = 0.0f;
	this->triangleMove.y = 0.0f;
	this->triangleMove.z = 0.0f;
	this->triangleTurn = 0;
	this->stagePushX = 0;
	this->stagePushY = 0;
	this->stagePushZ = 0;
	pos = next;
	angles[0] = this->angleX;
	angles[1] = this->angleY;
	angles[2] = this->angleZ;
	if (this->stageQuery.results.stageResultCnt > 0 || this->stageQuery.results.objectResultCnt > 0 || this->stageQuery.results.stageGrindPathResultCnt > 0 || this->stageQuery.results.objectGrindPathResultCnt > 0) {
		CollisionPlane * plane;
		result = this->FindRailOrWallAhead(&pos, angles, &body, &this->groundPlane);
		if (result != 0) {
			if (result == 2) {
				this->position = pos;
				return 2;
			}
			plane = &this->groundPlane;
		} else {
			plane = NULL;
			result = 0;
		}
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&pos.x);
		RotateX(angles[0]);
		RotateZ(angles[2]);
		RotateY(angles[1]);
		TransformVertex(&points[0].x, &this->somePlayerFile1[3].x);
		TransformVertex(&points[1].x, &this->somePlayerFile1[4].x);
		TransformVertex(&points[2].x, &this->somePlayerFile1[5].x);
		TransformVertex(&points[3].x, &this->somePlayerFile1[6].x);
		TransformVertex(&points[4].x, &this->somePlayerFile1[7].x);
		PopMatrix();
		UINT count = this->SweepSphere(&this->bodyPoints[0], &points[0], 0, contacts, 0, 0x1124, this->stats->move[this->invincible].stepDistance);
		count = this->SweepSphere(&this->bodyPoints[1], &points[1], 0, contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
		count = this->SweepSphere(&this->bodyPoints[2], &points[2], 0, contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
		count = this->SweepSphere(&this->bodyPoints[3], &points[3], 0, contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
		count = this->SweepSphere(&this->bodyPoints[4], &points[4], 0, contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
		if (count > 0) {
			this->PushOut(&offset, contacts, count, plane);
			vSum(&moved[0], &points[0], &offset);
			vSum(&moved[1], &points[1], &offset);
			vSum(&moved[2], &points[2], &offset);
			vSum(&moved[3], &points[3], &offset);
			vSum(&moved[4], &points[4], &offset);
			vAdd(&pos, &offset);
			UINT count2 = this->SweepBody(&moved[0], &points[0], contacts, count, 0x1124, this->stats->move[this->invincible].stepDistance);
			if (count2 > count) {
				pos.x = next.x;
				pos.y = next.y;
				pos.z = next.z;
				this->PushOut(&offset2, contacts, count2, plane);
				vAdd(&pos, &offset2);
			}
			if (from != NULL) {
				*angle = this->DirectionClass(from, &pos);
			} else {
				*angle = this->DirectionClass(&next, &pos);
			}
		}
	}
	if (this->surfaceFlags & 0x200) {
		this->FindFreePlace(&pos, angles);
		result = 0;
	} else if (result == 1) {
		this->FindGround(&pos, angles);
	}
	this->angleX = angles[0];
	this->angleY = angles[1];
	this->angleZ = angles[2];
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&pos.x);
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	TransformVertex(&this->position.x, NULL);
	TransformVertex(&this->bodyPoints[0].x, &this->somePlayerFile1[3].x);
	TransformVertex(&this->bodyPoints[1].x, &this->somePlayerFile1[4].x);
	TransformVertex(&this->bodyPoints[2].x, &this->somePlayerFile1[5].x);
	TransformVertex(&this->bodyPoints[3].x, &this->somePlayerFile1[6].x);
	TransformVertex(&this->bodyPoints[4].x, &this->somePlayerFile1[7].x);
	PopMatrix();
	this->groundY = this->position.y;
	if (result == 1 && g_playerFrame) {
		g_collisionManager.AddPoint(this->groundObjectId, this->m_ActID, &this->position, (float)this->stats->grindHitRadius_MAYBE);
	}
	return result;
}

// Address: 0x0008F070
// Status: matching
// Movement while airborne: sweep the five body points, resolve a ceiling
// contact without lowering the proposed position, then test for a wall ride.
// The original tests contacts[0].flags before checking contactCount, even if
// there were no contacts; that uninitialized read is retained here.
// lastWallPlane is reread at each use (a local copy costs an extra stack slot),
// and pos.y = next.y is written in both arms of the count test, as the
// original duplicates that store.
int CPlayer::MoveAirborne(int * angle, D3DVECTOR * from) {
	D3DVECTOR offset;
	D3DVECTOR pos;
	D3DVECTOR vertical;
	int result = 0;
	float savedSpeed;
	D3DVECTOR next;
	D3DVECTOR probeOffset;
	D3DVECTOR wallPos;
	D3DVECTOR points[5];
	D3DVECTOR projection;
	D3DVECTOR delta;
	D3DVECTOR shifted[5];
	D3DVECTOR dropped[5];
	SegmentHits probe;
	D3DVECTOR moved[5];
	CollisionContact ceiling[20];
	CollisionContact contacts[20];
	UINT contactCount = 0;
	// the speeds and the move of the ground left behind are a frame's: this step takes its share
	D3DVECTOR carried = this->triangleOffset;
	carried.x *= g_playerStep;
	carried.y *= g_playerStep;
	carried.z *= g_playerStep;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	SetTranslateTransformedCoord(&carried.x);
	SetTranslateTransformedCoord(&this->stagePushX);
	RotateY(this->angleY);
	RotateX(-this->pitch);
	// the fall's correction for this move (PlayerFallAdd), left by UpdateAir or ApplyFallStep
	float fallAdd = PlayerTickOf(this)->fallAdd;
	PlayerTickOf(this)->fallAdd = 0.0f;
	SetTranslateTransformed(0.0f, this->movementState == 2 && PlayerTickOf(this)->riseWaits ? 0.0f : (this->someSpeed + fallAdd) * g_playerStep, this->speedForwards * g_playerStep);
	TransformVertex(&next.x, &this->somePlayerFile1[8].x);
	PopMatrix();
	this->triangleMove.x = 0.0f;
	this->triangleMove.y = 0.0f;
	this->triangleMove.z = 0.0f;
	this->triangleTurn = 0;
	this->stagePushX = 0;
	this->stagePushY = 0;
	this->stagePushZ = 0;
	pos = next;
	if (this->skipRailSearch_MAYBE == 0) {
		if (this->FindRailAhead(&pos, &this->angleX, &this->bodyPoint5) ||
		    this->FindRailAhead(&pos, &this->angleX, &this->bodyPoint6)) {
			return 2;
		}
	}
	if (this->stageQuery.results.stageResultCnt > 0 || this->stageQuery.results.objectResultCnt > 0 || this->stageQuery.results.stageGrindPathResultCnt > 0 || this->stageQuery.results.objectGrindPathResultCnt > 0) {
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&pos.x);
		RotateY(this->angleY);
		RotateX(-this->pitch);
		SetTranslateTransformed(-this->somePlayerFile1[8].x, -this->somePlayerFile1[8].y, -this->somePlayerFile1[8].z);
		TransformVertex(&points[0].x, &this->somePlayerFile1[9].x);
		TransformVertex(&points[1].x, &this->somePlayerFile1[10].x);
		TransformVertex(&points[2].x, &this->somePlayerFile1[11].x);
		TransformVertex(&points[3].x, &this->somePlayerFile1[12].x);
		TransformVertex(&points[4].x, &this->somePlayerFile1[13].x);
		PopMatrix();
		contactCount = this->SweepSphere(&this->bodyPoints[0], &points[0], 0, contacts, 0, 0x1124, this->stats->move[this->invincible].stepDistance);
		contactCount = this->SweepSphere(&this->bodyPoints[1], &points[1], 0, contacts, contactCount, 0x1124, this->stats->move[this->invincible].stepDistance);
		contactCount = this->SweepSphere(&this->bodyPoints[2], &points[2], 0, contacts, contactCount, 0x1124, this->stats->move[this->invincible].stepDistance);
		contactCount = this->SweepSphere(&this->bodyPoints[3], &points[3], 0, contacts, contactCount, 0x1124, this->stats->move[this->invincible].stepDistance);
		contactCount = this->SweepSphere(&this->bodyPoints[4], &points[4], 0, contacts, contactCount, 0x1124, this->stats->move[this->invincible].stepDistance);
		if (contactCount > 0) {
			this->PushOut(&offset, contacts, contactCount, NULL);
			vSum(&moved[0], &points[0], &offset);
			vSum(&moved[1], &points[1], &offset);
			vSum(&moved[2], &points[2], &offset);
			vSum(&moved[3], &points[3], &offset);
			vSum(&moved[4], &points[4], &offset);
			vAdd(&pos, &offset);
			UINT previousCount = contactCount;
			contactCount = this->SweepBody(&moved[0], &points[0], contacts, contactCount, 0x1124, this->stats->move[this->invincible].stepDistance);
			if (contactCount > previousCount) {
				pos = next;
				this->PushOut(&offset, contacts, contactCount, NULL);
				vAdd(&pos, &offset);
			}
			vertical.x = 0.0f;
			vertical.y = next.y - pos.y;
			vertical.z = 0.0f;
			if (vertical.y < 0.0f) {
				vSum(&shifted[0], &points[0], &offset);
				vSum(&shifted[1], &points[1], &offset);
				vSum(&shifted[2], &points[2], &offset);
				vSum(&shifted[3], &points[3], &offset);
				vSum(&shifted[4], &points[4], &offset);
				vSum(&dropped[0], &shifted[0], &vertical);
				vSum(&dropped[1], &shifted[1], &vertical);
				vSum(&dropped[2], &shifted[2], &vertical);
				vSum(&dropped[3], &shifted[3], &vertical);
				vSum(&dropped[4], &shifted[4], &vertical);
				UINT count0 = this->SweepSphere(&shifted[0], &dropped[0], 0, ceiling, 0, 0x1124, this->stats->move[this->invincible].stepDistance);
				UINT count1 = this->SweepSphere(&shifted[1], &dropped[1], 0, ceiling, count0, 0x1124, this->stats->move[this->invincible].stepDistance);
				UINT count2 = this->SweepSphere(&shifted[2], &dropped[2], 0, ceiling, count1, 0x1124, this->stats->move[this->invincible].stepDistance);
				UINT count3 = this->SweepSphere(&shifted[3], &dropped[3], 0, ceiling, count2, 0x1124, this->stats->move[this->invincible].stepDistance);
				UINT count4 = this->SweepSphere(&shifted[4], &dropped[4], 0, ceiling, count3, 0x1124, this->stats->move[this->invincible].stepDistance);
				UINT count = this->DropSteepContacts(ceiling, count4);
				if (count > 0) {
					this->PushOut(&offset, ceiling, count, NULL);
					ceiling[count].plane.point.x = dropped[4].x;
					ceiling[count].madeBySphere = 0;
					ceiling[count].plane.point.y = dropped[4].y + this->stats->move[this->invincible].stepDistance;
					ceiling[count].plane.point.z = dropped[4].z;
					ceiling[count].plane.normal.x = 0.0f;
					ceiling[count].plane.normal.y = -1.0f;
					ceiling[count].plane.normal.z = 0.0f;
					ceiling[count].plane.distance = vDot(&ceiling[count].plane.point, &ceiling[count].plane.normal);
					ceiling[count].plane.flags_MAYBE = 0;
					ceiling[count].depth = 0.0f;
					count++;
					this->PushOut(&offset, ceiling, count, NULL);
					vAdd(&pos, &offset);
					pos.y = next.y;
				} else {
					pos.y = next.y;
				}
			}
			if (from != NULL) {
				*angle = this->TargetDirectionClass(from, &pos, -this->pitch);
			} else {
				*angle = this->TargetDirectionClass(&next, &pos, -this->pitch);
			}
		}
		result = this->HitStage(&pos, &this->angleX, &this->bodyPoint5);
		if (result == 0) {
			result = this->HitStage(&pos, &this->angleX, &this->bodyPoint6);
		}
		if (result == 1) {
			PushIdentityMatrix();
			SetTranslateTransformedCoord(&pos.x);
			TransformVertex(&this->position.x, NULL);
			TransformVertex(&this->bodyPoints[0].x, &this->somePlayerFile1[3].x);
			TransformVertex(&this->bodyPoints[1].x, &this->somePlayerFile1[4].x);
			TransformVertex(&this->bodyPoints[2].x, &this->somePlayerFile1[5].x);
			TransformVertex(&this->bodyPoints[3].x, &this->somePlayerFile1[6].x);
			TransformVertex(&this->bodyPoints[4].x, &this->somePlayerFile1[7].x);
			PopMatrix();
			savedSpeed = this->speedForwards;
			this->speedForwards = 0.0f;
			int movedResult = this->MoveStep(angle, NULL);
			this->speedForwards = savedSpeed;
			return movedResult;
		}
	}
	if ((contacts[0].flags & 0x20) && contactCount > 0 && this->skipRailSearch_MAYBE == 0) {
		int heading = this->HeadingOnPlane(&contacts[0].plane);
		int difference = AngleDiff(this->angleY, heading);
		int limit = this->params->railHeadingLimit;
		if (difference < limit && difference > -limit) {
			// The original computes and discards this angle.
			ATan(contacts[0].plane.point.x, contacts[0].plane.point.z);
			PushIdentityMatrix();
			SetTranslateTransformedCoord(&pos.x);
			RotateY(heading);
			RotateX(-this->pitch);
			SetTranslateTransformedCoord(&this->somePlayerFile1[22].x);
			TransformVertex(&points[0].x, NULL);
			probeOffset.x = this->stats->move[this->invincible].wallProbe[0]; // +0x134
			probeOffset.y = 0.0f;
			probeOffset.z = 0.0f;
			TransformVertex(&points[1].x, &probeOffset.x);
			probeOffset.x = -this->stats->move[this->invincible].wallProbe[0];
			probeOffset.y = 0.0f;
			probeOffset.z = 0.0f;
			TransformVertex(&points[2].x, &probeOffset.x);
			PopMatrix();
			BOOL wall = FALSE;
			if (g_collisionManager.TraceSegment(&this->stageQuery.results, &points[0], &points[1], &probe, 0x20, -1)) {
				this->wallOnNegativeX = 0;
				wall = TRUE;
			} else if (g_collisionManager.TraceSegment(&this->stageQuery.results, &points[0], &points[2], &probe, 0x20, -1)) {
				this->wallOnNegativeX = 1;
				wall = TRUE;
			}
			if (wall) {
				void * hit;
				if (g_collisionManager.NearestContact(&probe, &hit)) {
					SegmentObjectHit * object = (SegmentObjectHit *)hit;
					offset = object->tri.point;
					vertical = object->tri.normal;
					this->surfaceAttribute = object->tri.attribute;
					MakePlane((float *)&this->surfacePlane, (float *)&object->vertices[0], (float *)&object->tri.vertices[1], (float *)&object->tri.vertices[2]);
				} else {
					SegmentStageHit * tri = (SegmentStageHit *)hit;
					offset = tri->point;
					vertical = tri->normal;
					this->surfaceAttribute = tri->attribute;
					MakePlane((float *)&this->surfacePlane, (float *)&tri->vertices[0], (float *)&tri->vertices[1], (float *)&tri->vertices[2]);
				}
				vertical.y = 0.0f;
				vNormalized(&vertical, &vertical);
				wallPos.x = vertical.x * this->stats->move[this->invincible].wallProbe[1] + offset.x; // +0x138
				wallPos.y = vertical.y * this->stats->move[this->invincible].wallProbe[1] + offset.y;
				wallPos.z = vertical.z * this->stats->move[this->invincible].wallProbe[1] + offset.z;
				BOOL take = TRUE;
				if (this->lastWallPlane != 0 && vDot(&this->lastWallPlane->normal, &this->surfacePlane.normal) > 0.0f) {
					if (DistanceToPlane((float *)&projection, (float *)&offset, (float *)this->lastWallPlane) < 1.0f) {
						take = FALSE;
					} else {
						delta.x = offset.x - projection.x;
						delta.y = offset.y - projection.y;
						delta.z = offset.z - projection.z;
						if (vDot(&delta, &this->lastWallPlane->normal) < 0.0f) {
							take = FALSE;
						}
					}
				}
				if (take) {
					this->angleY = heading;
					this->savedPitch = this->pitch;
					result = 3;
					pos = wallPos;
					this->wallPlane_MAYBE = this->surfacePlane;
					this->lastWallPlane = &this->wallPlane_MAYBE;
				}
			}
		}
	}
	this->bodyPoint5 = pos;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&pos.x);
	RotateY(this->angleY);
	RotateX(-this->pitch);
	TransformVertex(&this->bodyPoint6.x, &g_bodyPoint6Offset_MAYBE.x);
	SetTranslateTransformed(-this->somePlayerFile1[8].x, -this->somePlayerFile1[8].y, -this->somePlayerFile1[8].z);
	TransformVertex(&this->position.x, NULL);
	TransformVertex(&this->bodyPoints[0].x, &this->somePlayerFile1[9].x);
	TransformVertex(&this->bodyPoints[1].x, &this->somePlayerFile1[10].x);
	TransformVertex(&this->bodyPoints[2].x, &this->somePlayerFile1[11].x);
	TransformVertex(&this->bodyPoints[3].x, &this->somePlayerFile1[12].x);
	TransformVertex(&this->bodyPoints[4].x, &this->somePlayerFile1[13].x);
	PopMatrix();
	this->grindMaskFlag_MAYBE = 0;
	this->stageMaskFlag_MAYBE = 0;
	return result;
}

// The search for a rail beside the end of the one ground (FindSideRail), from the point past the end. At 60 Hz that
// point is a whole frame's move past the last place on the rail, and a rail whose end lies beside this one's is taken
// only while that reach still meets it: two cables that come down to the ground side by side (the Garage) pass the
// skater between their ends until the speed carries the point past them, half a second. A tick's move past, the point
// never left their reach, and the skater went from one end to the other for ever. The search is from as far past the
// end as a 60 Hz frame goes.
static BOOL FindSideRailAtEnd(CPlayer * player, D3DVECTOR * base, D3DVECTOR * next) {
	PlayerTickState * tick = PlayerTickOf(player);
	if (g_playerStep == 1.0f || tick->grindMoveStep <= 0.0f) {
		return player->FindSideRail(base, next, &player->angleX);
	}
	float share = (1.0f - g_playerStep) / tick->grindMoveStep;
	D3DVECTOR ahead;
	ahead.x = next->x + tick->grindMove.x * share;
	ahead.y = next->y + tick->grindMove.y * share;
	ahead.z = next->z + tick->grindMove.z * share;
	if (!player->FindSideRail(base, &ahead, &player->angleX)) {
		return FALSE;
	}
	*next = ahead;
	return TRUE;
}

// Address: 0x0008FE10
// Status: matching
// Quality: stand-in (locals gathered in an anonymous struct only to order their stack slots)
// Advances along a grind rail, updating its tangent, normal and body points.
// PlaceOnPath gets the interpolated point rail.next as its base.
int CPlayer::AdvanceGrind(int * angle) {
	float length;
	float pos;
	int prev;
	int result = 2;
	float dot;
	struct {
		D3DVECTOR next;
		D3DVECTOR base;
		D3DVECTOR up;
		D3DVECTOR a;
		D3DVECTOR b;
		D3DVECTOR na;
		D3DVECTOR nb;
	} rail;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	SetTranslateTransformedCoord(&this->stagePushX);
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	TransformVertex(&rail.base.x, NULL);
	PopMatrix();
	this->triangleMove.x = 0.0f;
	this->triangleMove.y = 0.0f;
	this->triangleMove.z = 0.0f;
	this->triangleTurn = 0;
	this->stagePushX = 0;
	this->stagePushY = 0;
	this->stagePushZ = 0;
	GrindPathNode * points;
	int count;
	if (this->railFound != 0) {
		points = this->railPath->nodes;
		count = this->railPath->nodeCnt;
	} else {
		ObjectGrindPathNode * object = g_collisionManager.FindGrindPathNode(this->railObjectId);
		if (object != NULL && object->active != 0) {
			points = object->nodes[object->nodeSet];
			count = object->nodeCnt;
		} else {
			// count is left uninitialized here (the original's register holds
			// the caller's angle pointer); it is not read when points is NULL.
			points = NULL;
			result = 0;
		}
	}
	rail.next = rail.base;
	if (points != NULL) {
		int index;
		if (this->railForward != 0) {
			index = this->railSegment;
			if (index > 0) {
				this->PathPointIndex(&rail.a, points, index - 1, count);
				this->PathPointIndex(&rail.b, points, index, count);
				length = vDist(&rail.a, &rail.b);
				pos = (1.0f - this->railT) * length + this->speedForwards * g_playerStep;
				prev = index - 1;
				do {
					if (pos > length) {
						pos -= length;
						index--;
						prev--;
						this->PathPointIndex(&rail.a, points, prev, count);
						this->PathPointIndex(&rail.b, points, index, count);
						length = vDist(&rail.a, &rail.b);
					} else if (pos < 0.0f) {
						index++;
						prev++;
						this->PathPointIndex(&rail.a, points, prev, count);
						this->PathPointIndex(&rail.b, points, index, count);
						length = vDist(&rail.a, &rail.b);
						pos += length;
					}
					if (length > 0.0f) {
						this->railT = 1.0f - pos / length;
					} else {
						this->railT = 1.0f;
					}
					this->railSegment = index;
					this->PathPointIndex(&rail.a, points, prev, count);
					this->PathPointIndex(&rail.b, points, index, count);
					rail.next.x = (rail.b.x - rail.a.x) * this->railT + rail.a.x;
					rail.next.y = (rail.b.y - rail.a.y) * this->railT + rail.a.y;
					rail.next.z = (rail.b.z - rail.a.z) * this->railT + rail.a.z;
					this->railDirection.x = rail.a.x - rail.b.x;
					this->railDirection.y = rail.a.y - rail.b.y;
					this->railDirection.z = rail.a.z - rail.b.z;
					this->PathNormalIndex(&rail.na, points, prev, count);
					this->PathNormalIndex(&rail.nb, points, index, count);
					this->railPoint.x = (rail.nb.x - rail.na.x) * this->railT + rail.na.x;
					this->railPoint.y = (rail.nb.y - rail.na.y) * this->railT + rail.na.y;
					this->railPoint.z = (rail.nb.z - rail.na.z) * this->railT + rail.na.z;
					this->PlaceOnPath(&rail.next, &this->railDirection, points, count, index, this->railT, TRUE);
					this->slopeAngle = this->Elevation(&this->railDirection);
				} while (pos > length || pos < 0.0f);
				if (index <= 0 || index >= count) {
					result = 0;
				}
			}
		} else {
			index = this->railSegment;
			if (index < count) {
				this->PathPointIndex(&rail.a, points, index - 1, count);
				this->PathPointIndex(&rail.b, points, index, count);
				length = vDist(&rail.a, &rail.b);
				pos = length * this->railT + this->speedForwards * g_playerStep;
				prev = index - 1;
				do {
					if (pos > length) {
						pos -= length;
						index++;
						prev++;
						this->PathPointIndex(&rail.a, points, prev, count);
						this->PathPointIndex(&rail.b, points, index, count);
						length = vDist(&rail.a, &rail.b);
					} else if (pos < 0.0f) {
						index--;
						prev--;
						this->PathPointIndex(&rail.a, points, prev, count);
						this->PathPointIndex(&rail.b, points, index, count);
						length = vDist(&rail.a, &rail.b);
						pos += length;
					}
					if (length > 0.0f) {
						this->railT = pos / length;
					} else {
						this->railT = 0.0f;
					}
					this->railSegment = index;
					this->PathPointIndex(&rail.a, points, prev, count);
					this->PathPointIndex(&rail.b, points, index, count);
					rail.next.x = (rail.b.x - rail.a.x) * this->railT + rail.a.x;
					rail.next.y = (rail.b.y - rail.a.y) * this->railT + rail.a.y;
					rail.next.z = (rail.b.z - rail.a.z) * this->railT + rail.a.z;
					this->railDirection.x = rail.b.x - rail.a.x;
					this->railDirection.y = rail.b.y - rail.a.y;
					this->railDirection.z = rail.b.z - rail.a.z;
					this->PathNormalIndex(&rail.na, points, prev, count);
					this->PathNormalIndex(&rail.nb, points, index, count);
					this->railPoint.x = (rail.nb.x - rail.na.x) * this->railT + rail.na.x;
					this->railPoint.y = (rail.nb.y - rail.na.y) * this->railT + rail.na.y;
					this->railPoint.z = (rail.nb.z - rail.na.z) * this->railT + rail.na.z;
					this->PlaceOnPath(&rail.next, &this->railDirection, points, count, index, this->railT, FALSE);
					this->slopeAngle = this->Elevation(&this->railDirection);
				} while (pos > length || pos < 0.0f);
				if (index <= 0 || index >= count) {
					result = 0;
				}
			}
		}
	}
	rail.up.x = 0.0f;
	rail.up.y = 1.0f;
	rail.up.z = 0.0f;
	vNormalized(&this->railDirection, &this->railDirection);
	dot = vDot(&this->railDirection, &rail.up);
	if (result == 2) {
		// this tick's move along the rail, for the rail's end (MoveStep)
		PlayerTickState * tick = PlayerTickOf(this);
		vDiff(&tick->grindMove, &rail.next, &rail.base);
		tick->grindMoveStep = g_playerStep;
		if (this->railFound == 0 && g_playerFrame) {
			g_collisionManager.AddHit(this->railObjectId, this->m_ActID, this->railSegment, this->railT, (float)this->stats->grindHitRadius_MAYBE, this->railForward);
		}
		if (FAbs(dot) > 0.9f || this->railPoint.y < 0.0f) {
			this->verticalGrind = 1;
			if (dot > 0.0f) this->railMirrored_MAYBE = 1;
			else this->railMirrored_MAYBE = 0;
			this->grindYaw = this->Yaw(&this->railPoint);
		} else {
			this->verticalGrind = 0;
		}
	} else if (FindSideRailAtEnd(this, &rail.base, &rail.next)) {
		result = 2;
		PlayerTickOf(this)->grindMoveStep = 0.0f;   // onto another rail: not a move along this one
	} else {
		// off the end of the rail. At 60 Hz the frame that passes the end steps a whole frame's move off the last
		// place on the rail, and what it meets there depends on that reach: the push out of a wall at the end is as
		// deep as the leaning body of the grind was in it (the grind is not kept out of walls) and is given to the
		// place a frame's move on, and the search for the next rail is made from there. A tick's move on, the same
		// push left the skater a frame's move less a tick's further back, behind the rail's end, which was taken
		// again (grind, skate, grind at a fence, Shibuya Terminal), and the search met rails the frame's reach is
		// past (a pole between the Garage's cables). The tick that leaves the rail makes a 60 Hz frame's step.
		float step = g_playerStep;
		PlayerTickOf(this)->grindMoveStep = 0.0f;
		g_playerStep = 1.0f;
		g_step = 1.0f;
		int moved = this->MoveStep(angle, &rail.next);
		g_playerStep = step;
		g_step = step;
		return moved;
	}
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&rail.next.x);
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	TransformVertex(&this->position.x, NULL);
	TransformVertex(&this->bodyPoints[0].x, &this->somePlayerFile1[17].x);
	TransformVertex(&this->bodyPoints[1].x, &this->somePlayerFile1[18].x);
	TransformVertex(&this->bodyPoints[2].x, &this->somePlayerFile1[19].x);
	TransformVertex(&this->bodyPoints[3].x, &this->somePlayerFile1[20].x);
	TransformVertex(&this->bodyPoints[4].x, &this->somePlayerFile1[21].x);
	PopMatrix();
	this->groundY = this->position.y;
	return 2;
}

extern D3DVECTOR g_bodyPoint6Offset_MAYBE;


/* JSRF Decompilation: JSRF/Player/PlayerDamage.cpp
A separate object: functions of PlayerLandState call forward into it, and a function never lies below a callee of its own object.
*/

#include "PlayerLandState.hpp"
#include "PlayerStateTables.hpp" // PlayerStateEntry
#include "../../MUSASHI/MMath.hpp"
#include "PlayerTick.hpp"

// The cases of the first switch pick the hit reaction (PlayReactionVoice0 and
// relatives) and the second the effect action created for it (CPickupEffect).
extern void HostLog(const char * format, ...);
BOOL NetGhostIs(const CPlayer * player);

// Address: 0x00092FF0
// Status: matching
void CPlayer::dealDamage_MAYBE(UINT damage, int reaction, UINT idOfSomethingToCreate, int dropsBall) {
	this->boostTimer = 0;
	if (this->invulnerableTimer <= 0) {
		if (dropsBall != 0) {
			dropBall();
		}
		switch (reaction) {
		case 0:
			PlayReactionVoice0();
			RumbleHit();
			break;
		case 1:
			PlayReactionVoice1();
			RumbleHit();
			break;
		case 2:
			PlayReactionVoice2();
			RumbleHit();
			break;
		case 3:
			PlayReactionVoice3();
			RumbleHit();
			break;
		case 4:
			PlayReactionVoice4();
			RumbleHit();
			PlayProfKDamageClip();
			break;
		}
		switch (idOfSomethingToCreate) {
		case 1:
			new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0xE, 0xB);
			break;
		case 2:
			new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0xF, 0xB);
			break;
		case 3:
			new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x10, 0xB);
			break;
		case 4:
			new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x11, 0xB);
			break;
		case 5:
			new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x12, 0xB);
			break;
		case 6:
			new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0x11, 0xB);
			break;
		}
		if (this->willPlayVictoryDance == 0 && this->team != this->contactTeam) {
			int staminaOrig = this->stamina;
			this->stamina = staminaOrig - damage;
			int staminaTired = this->stats->tiredStamina;
			if (staminaOrig > staminaTired && (int)(staminaOrig - damage) <= staminaTired) {
				PlayProfKLowStaminaClip();
			}
			if (this->stamina <= 0) {
				this->stamina = 0;
				this->dead = 1;
			} else {
				this->flashTimer = this->params->invulnerableTime;
			}
		}
		this->invulnerableTimer = this->params->invulnerableTime;
	}
}

// Address: 0x00093240
// Status: matching
void CPlayer::UpdateDrop() {
	int first;
	int second;
	if (g_playerFrame) {
		FollowTagStamina();
	}
	FindPriorityContact(&first, &second);
	int angle = 0;
	MoveStep(&angle, NULL);
	ClearOverlayState();
	if (this->animationDone != 0) {
		this->invulnerableTimer = this->params->invulnerableTime;
		this->movementState = MOVESTATE_CRAWL;
		return;
	}
	this->dropFade_MAYBE = this->dropFade_MAYBE - 0.011111111f * g_playerStep;
	if (this->dropFade_MAYBE < 0.0f) {
		this->dropFade_MAYBE = 0.0f;
	}
	ApplyDeceleration();
}

// Steers the crawl: while the stick is held it creeps at 0.23148148 and turns
// toward the heading by TurnAngle with a step scaled by 1820.0; the timer
// dropFrames counts down by the stat at PlayerStats 0x18 (0x1C with the button
// of mask 0x10000 held) and rising starts when it reaches zero.
// The gauge is lowered through a pointer and then tested through the
// member: the original stores it (fstp) and reloads it for the test, where an
// update and test of the member keep the value on the FPU (fst).
// Address: 0x000932E0
// Status: matching
void CPlayer::SteerCrawl() {
	int first;
	int second;
	if (g_playerFrame) {
		FollowTagStamina();
	}
	FindPriorityContact(&first, &second);
	int angle = 0;
	MoveStep(&angle, NULL);
	ClearOverlayState();
	if (StickMagnitude() > 0.5f && this->animationLocked == 0) {
		float step = (1.0f - FAbs(this->speedForwards) / this->stats->move[this->invincible].maxSkateSpeed) * this->stats->move[this->invincible].turnSpread + this->stats->move[this->invincible].turnBase;
		this->speedForwards = 0.23148148f;
		int turn = AngleDiff(StickAngle(), this->angleY);
		int size = turn < 0 ? -turn : turn;
		SmoothStick(turn, (float)size / this->stats->move[this->invincible].angleLimit);
		this->angleY = TurnAngle(this->angleY, StickAngle(), PlayerWhole(&PlayerTickOf(this)->turnRest, step * 1820.0f));
		this->requestedAnimation = 0xA8;
	} else {
		this->speedForwards = 0.0f;
		this->requestedAnimation = 0xA7;
	}
	// the wait runs down by this tick's share; a press takes its frame's bonus whole, on the tick it comes
	if (getInputMask_MAYBE() & 0x10000) {
		this->dropFrames -= this->stats->dropRateHeld * 60.0f - this->stats->dropRate * 60.0f * (1.0f - g_playerStep);
	} else {
		this->dropFrames -= this->stats->dropRate * 60.0f * g_playerStep;
	}
	if (this->dropFrames <= 0.0f) {
		this->speedForwards = 0.0f;
		this->requestedAnimation = 0xA9;
		this->movementState = MOVESTATE_RISE;
	}
}

// Address: 0x000934A0
// Status: matching
void CPlayer::UpdateHitFrame_MAYBE() {
	AddGroundStageQuery_MAYBE();
	SetupSphereQuery();
	PlaceBackTag();
}

// Address: 0x000934C0
// Status: matching
void CPlayer::UpdateRise() {
	int first;
	int second;
	if (g_playerFrame) {
		FollowTagStamina();
	}
	FindPriorityContact(&first, &second);
	int angle = 0;
	MoveStep(&angle, NULL);
	ClearOverlayState();
	if (this->animationDone != 0) {
		NextState(1);
	}
}

// Address: 0x00093520
// Status: matching
int CPlayer::ReverseRamHit91
() {
	this->cameraMode = CAMMODE_DEFAULT;
	this->hitRecoverFrames = 0x78;
	this->skipRailSearch_MAYBE = 1;
	this->requestedAnimation = 0x91;
	this->speedForwards = this->speedForwards * -1.0f;
	this->animationLocked = 1;
	dropBall();
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return 0;
}

// Address: 0x00093590
// Status: matching
int CPlayer::ReverseRamLayerA4
() {
	this->cameraMode = CAMMODE_DEFAULT;
	this->hitRecoverFrames = 0x78;
	this->speedForwards = this->speedForwards * -1.0f;
	this->skipRailSearch_MAYBE = 1;
	PlayerStateEntry * a = GetStateEntry(0xA4);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	dropBall();
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 0);
	return 0;
}

// Address: 0x00093610
// Status: matching
int CPlayer::ReverseRamLayerA5
() {
	this->cameraMode = CAMMODE_DEFAULT;
	this->hitRecoverFrames = 0x78;
	this->speedForwards = this->speedForwards * -1.0f;
	this->skipRailSearch_MAYBE = 1;
	PlayerStateEntry * a = GetStateEntry(0xA5);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	dropBall();
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 0);
	return 0;
}

// Address: 0x00093690
// Status: matching
int CPlayer::ReverseLightContact
() {
	return ReverseLightHit();
}

// Address: 0x000936A0
// Status: matching
int CPlayer::LayerHitA4
() {
	PlayerStateEntry * a = GetStateEntry(0xA4);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	return 0;
}

// Address: 0x000936E0
// Status: matching
int CPlayer::LayerHitA5
() {
	PlayerStateEntry * a = GetStateEntry(0xA5);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	return 0;
}

// Address: 0x00093720
// Status: matching
int CPlayer::ShoutBump
() {
	BumpType0();
	PlayBump();
	PlayShoutVoice_MAYBE();
	this->animationLocked = 1;
	return 0;
}

// Address: 0x00093750
// Status: matching
int CPlayer::PassBallBackJump
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return StartBackwardJump();
}

// Address: 0x00093790
// Status: matching
int CPlayer::PassBallForwardJump
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return StartForwardJump();
}

// Address: 0x000937D0
// Status: matching
int CPlayer::PassBallReverseHit
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return ReverseHitDamaged();
}

// Address: 0x00093810
// Status: matching
int CPlayer::PassBallReverseLight
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return ReverseLightHit();
}

// Address: 0x00093850
// Status: matching
int CPlayer::DropBallReverseHalfHeavy
() {
	dropBall();
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 1);
	return ReverseHalfHeavyHit();
}

// Address: 0x00093880
// Status: matching
int CPlayer::DropBallLayerA4
() {
	PlayerStateEntry * a = GetStateEntry(0xA4);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	dropBall();
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 1);
	return 0;
}

// Address: 0x000938D0
// Status: matching
int CPlayer::DropBallLayerA5
() {
	PlayerStateEntry * a = GetStateEntry(0xA5);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	dropBall();
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 1);
	return 0;
}

// Address: 0x00093920
// Status: matching
int CPlayer::DealRamDamage
() {
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return 0;
}

// Address: 0x00093940
// Status: matching
int CPlayer::RamReverseHeavy
() {
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return ReverseHeavyHit();
}

// Address: 0x00093970
// Status: matching
int CPlayer::RamLayerA4
() {
	PlayerStateEntry * a = GetStateEntry(0xA4);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 0);
	return 0;
}

// Address: 0x000939C0
// Status: matching
int CPlayer::RamLayerA5
() {
	PlayerStateEntry * a = GetStateEntry(0xA5);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 0);
	return 0;
}

// Address: 0x00093A10
// Status: matching
int CPlayer::BumpRam
() {
	BumpType0();
	PlayBump();
	PlayShoutVoice_MAYBE();
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return 0;
}

// Address: 0x00093A50
// Status: matching
int CPlayer::PassBallReverseHeavy
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return ReverseHeavyHit();
}

// Address: 0x00093A90
// Status: matching
int CPlayer::ReverseDropBall
() {
	this->speedForwards = -this->speedForwards;
	dropBall();
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 1);
	return 0;
}

// Address: 0x00093AD0
// Status: matching
int CPlayer::PassBallBackJumpPlain
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return StartBackwardJumpPlain_MAYBE();
}

// Address: 0x00093B10
// Status: matching
int CPlayer::PassBallForwardJumpPlain
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return StartForwardJumpPlain_MAYBE();
}

// Address: 0x00093B50
// Status: matching
int CPlayer::ReverseHitDamagedDrop
() {
	ReverseHitDamaged();
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 1);
	return 1;
}

// Address: 0x00093B80
// Status: matching
int CPlayer::ReverseLightDrop
() {
	ReverseLightHit();
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 1);
	return 1;
}

// Address: 0x00093BB0
// Status: matching
int CPlayer::HalfSpeedHitA3
() {
	this->requestedAnimation = 0xA3;
	this->speedForwards = this->speedForwards * 0.5f;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 1);
	return 0;
}

// Address: 0x00093BF0
// Status: matching
int CPlayer::HalfSpeedHitA4
() {
	this->requestedAnimation = 0xA4;
	this->speedForwards = this->speedForwards * 0.5f;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 1);
	return 0;
}

// Address: 0x00093C30
// Status: matching
int CPlayer::StopHitAir
() {
	this->speedForwards = 0.0f;
	this->someSpeed = 0.0f;
	this->airFrames = 0;
	this->requestedAnimation = 0xA0;
	this->animationLocked = 1;
	this->airPhase = 2;
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 1);
	return 0;
}

// Address: 0x00093C80
// Status: matching
int CPlayer::HitA1Drop
() {
	this->requestedAnimation = 0xA1;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 1);
	return 0;
}

// Address: 0x00093CB0
// Status: matching
int CPlayer::HitA2Drop
() {
	this->requestedAnimation = 0xA2;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 1);
	return 0;
}

// Address: 0x00093CE0
// Status: matching
BOOL CPlayer::methodReturn0() {
	return 0;
}

// Address: 0x00093CF0
// Status: matching
int CPlayer::TurnTiredBackJump
() {
	this->angleY = this->contactAngle;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 6, 0);
	this->tiredTimer = 0xB4;
	return StartBackwardJump();
}

// Address: 0x00093D40
// Status: matching
int CPlayer::TurnTiredBackJumpPlain
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 6, 0);
	this->angleY = this->contactAngle;
	this->tiredTimer = 0xB4;
	return StartBackwardJumpPlain_MAYBE();
}

// Address: 0x00093D90
// Status: matching
int CPlayer::TiredBackJumpPlain
() {
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 6, 0);
	this->tiredTimer = 0xB4;
	return StartBackwardJumpPlain_MAYBE();
}

// Address: 0x00093DE0
// Status: matching
int CPlayer::GunHitRandomA4A5
() {
	UINT roll = playerRNG(100);
	this->speedForwards = this->speedForwards * 0.5f;
	this->requestedAnimation = roll < 0x32 ? 0xA4 : 0xA5;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageGun, 0, 5, 1);
	return 0;
}

// Address: 0x00093E40
// Status: matching
int CPlayer::GunHitA4
() {
	this->requestedAnimation = 0xA4;
	this->speedForwards = this->speedForwards * 0.5f;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageGun, 0, 5, 1);
	return 0;
}

// Address: 0x00093E80
// Status: matching
int CPlayer::GunHitA5
() {
	this->requestedAnimation = 0xA5;
	this->speedForwards = this->speedForwards * 0.5f;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageGun, 0, 5, 1);
	return 0;
}

// Address: 0x00093EC0
// Status: matching
int CPlayer::GunHitRandomA1A2
() {
	UINT roll = playerRNG(100);
	this->requestedAnimation = roll < 0x32 ? 0xA1 : 0xA2;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageGun, 0, 5, 1);
	return 0;
}

// Address: 0x00093F00
// Status: matching
int CPlayer::GunHitA1
() {
	this->requestedAnimation = 0xA1;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageGun, 0, 5, 1);
	return 0;
}

// Address: 0x00093F30
// Status: matching
int CPlayer::GunHitA2
() {
	this->requestedAnimation = 0xA2;
	this->animationLocked = 1;
	dealDamage_MAYBE(this->stats->damageGun, 0, 5, 1);
	return 0;
}

// Address: 0x00093F60
// Status: matching
int CPlayer::MiscContact(int kind, float unused) {
	this->cameraMode = CAMMODE_DEFAULT;
	dealDamage_MAYBE(this->stats->damageMisc, 2, 2, 1);
	this->angleY = this->contactAngle;
	PlayReactionVoice2();
	return (this->*g_miscContactHandlers[kind])();
}

// Address: 0x00093FB0
// Status: matching
int CPlayer::damageMisc1(int kind, float unused) {
	this->cameraMode = CAMMODE_DEFAULT;
	dealDamage_MAYBE(this->stats->damageMisc, 2, 2, 1);
	this->angleY = this->contactAngle;
	return (this->*g_damageMisc1Handlers[kind])();
}

// Address: 0x00094000
// Status: matching
int CPlayer::ExplosionContact(int kind, float unused) {
	HostLog("player: a blast hits this one (%s)", NetGhostIs(this) ? "a stand-in" : "this game's own");
	this->cameraMode = CAMMODE_DEFAULT;
	dealDamage_MAYBE(this->stats->damageExplosion, 2, 5, 1);
	this->angleY = this->contactAngle;
	return (this->*g_explosionContactHandlers[kind])();
}

// Address: 0x00094050
// Status: matching
int CPlayer::damageExplosion(int kind, float unused) {
	HostLog("player: a blast hits this one (%s)", NetGhostIs(this) ? "a stand-in" : "this game's own");
	this->cameraMode = CAMMODE_DEFAULT;
	dealDamage_MAYBE(this->stats->damageExplosion, 2, 5, 1);
	this->angleY = this->contactAngle;
	return (this->*g_damageExplosionHandlers[kind])();
}

// Address: 0x000940A0
// Status: matching
int CPlayer::SlowCopContact(int kind, float hitSpeed) {
	this->cameraMode = CAMMODE_DEFAULT;
	if (this->speedForwards > 1.3888888f) {
		return 0;
	}
	if (CountSetEntries() != 0) {
		dealDamage_MAYBE(this->stats->damageCopHold, 1, 1, 1);
	} else {
		dealDamage_MAYBE(this->stats->damageRam, 1, 1, 1);
	}
	if (hitSpeed > 0.6944444f) {
		int result = (this->*g_slowCopMidHandlers[kind])();
		this->invulnerableTimer = this->params->invulnerableTime;
		return result;
	}
	int result = (this->*g_slowCopSoftHandlers[kind])();
	this->invulnerableTimer = this->params->invulnerableTime;
	return result;
}

// A hit that does not stop the player costs a third of the forward speed
inline void CPlayer::LoseSpeed() {
	this->speedForwards = this->speedForwards * 0.6666667f;
}

// Address: 0x00094150
// Status: matching
int CPlayer::damageCop_MAYBE(int kind, float hitSpeed) {
	this->cameraMode = CAMMODE_DEFAULT;
	if (CountSetEntries() != 0) {
		dealDamage_MAYBE(this->stats->damageCopHold, 1, 1, 1);
	} else {
		dealDamage_MAYBE(this->stats->damageRam, 1, 1, 1);
	}
	if (this->speedForwards > 1.3888888f) {
		return 0;
	}
	if (hitSpeed > 0.23148148f) {
		int result = (this->*g_damageCopMidHandlers[kind])();
		this->invulnerableTimer = this->params->invulnerableTime;
		return result;
	}
	int result = (this->*g_damageCopSoftHandlers[kind])();
	this->invulnerableTimer = this->params->invulnerableTime;
	return result;
}

// Address: 0x000941F0
// Status: matching
int CPlayer::FenceContact(int kind, float unused) {
	this->cameraMode = CAMMODE_DEFAULT;
	dealDamage_MAYBE(this->stats->damageFence, 2, 4, 1);
	this->angleY = this->contactAngle;
	return (this->*g_fenceContactHandlers[kind])();
}

// Address: 0x00094240
// Status: matching
int CPlayer::damageMisc2(int kind, float unused) {
	this->cameraMode = CAMMODE_DEFAULT;
	dealDamage_MAYBE(this->stats->damageMisc, 2, 4, 1);
	this->angleY = this->contactAngle;
	return (this->*g_damageMisc2Handlers[kind])();
}

// Address: 0x00094290
// Status: matching
int CPlayer::damageFire(int kind, float unused) {
	this->cameraMode = CAMMODE_DEFAULT;
	dealDamage_MAYBE(this->stats->damageFire, 4, 3, 1);
	this->contactTimer_MAYBE = 0xB4;
	SetLayerAnimation(0xEE, 0xB4);
	return 0;
}

// Address: 0x000942E0
// Status: matching
int CPlayer::RamHitA3
() {
	this->requestedAnimation = 0xA3;
	this->ramTimer = 0x3C;
	this->ramSpeed = this->speedForwards;
	this->animationLocked = 1;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return 0;
}

// Address: 0x00094340
// Status: matching
int CPlayer::RamLayerA4Slow
() {
	PlayerStateEntry * a = GetStateEntry(0xA4);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	this->LoseSpeed();
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 0);
	return 0;
}

// Address: 0x000943B0
// Status: matching
int CPlayer::RamLayerA5Slow
() {
	PlayerStateEntry * a = GetStateEntry(0xA5);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	this->LoseSpeed();
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 0);
	return 0;
}

// Address: 0x00094420
// Status: matching
int CPlayer::RamHitA94
() {
	this->requestedAnimation = 0x94;
	this->ramTimer = 0x3C;
	this->ramSpeed = this->speedForwards;
	this->animationLocked = 1;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return 0;
}

// Address: 0x00094480
// Status: matching
int CPlayer::RamLayerA4Pass
() {
	PlayerStateEntry * a = GetStateEntry(0xA4);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	this->ramTimer = 0x3C;
	this->ramSpeed = this->speedForwards;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 0);
	return 0;
}

// Address: 0x00094500
// Status: matching
int CPlayer::RamLayerA5Pass
() {
	PlayerStateEntry * a = GetStateEntry(0xA5);
	SetLayerAnimation(a->firstAnimation, (int)EntryAnimationFrames(a->firstAnimation));
	this->ramTimer = 0x3C;
	this->ramSpeed = this->speedForwards;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 0, 1, 0);
	return 0;
}

// Address: 0x00094580
// Status: matching
int CPlayer::SlowRamHit91
() {
	this->LoseSpeed();
	this->requestedAnimation = 0x91;
	this->animationLocked = 1;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return 0;
}

// Address: 0x000945E0
// Status: matching
int CPlayer::RamStart
() {
	this->ramTimer = 0x3C;
	this->ramSpeed = this->speedForwards;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return 0;
}

// Address: 0x00094630
// Status: matching
int CPlayer::LoseSpeedDamage
() {
	this->LoseSpeed();
	dealDamage_MAYBE(this->stats->damageRam, 1, 1, 0);
	return 0;
}

// ramSpeed keeps the speed the player starts with. It is copied from
// speedForwards after the timers: VC7 then copies both with dword moves
// (mov edx, ecx), where one float local or a chained assignment goes through
// the FPU and a second read of the stats reloads it.
// Address: 0x00094660
// Status: matching
int CPlayer::TiredRamHitA3() {
	this->requestedAnimation = 0xA3;
	this->speedForwards = this->stats->move[0].flatSkateSpeed;
	this->ramTimer = 0x3C;
	this->tiredTimer = 0xB4;
	this->ramSpeed = this->speedForwards;
	this->angleY = this->contactAngle;
	this->animationLocked = 1;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 6, 0);
	return 0;
}

// Same shape as TiredRamHitA3.
// Address: 0x000946F0
// Status: matching
int CPlayer::TiredRamHitA94() {
	this->requestedAnimation = 0x94;
	this->speedForwards = this->stats->move[0].flatSkateSpeed;
	this->ramTimer = 0x3C;
	this->tiredTimer = 0xB4;
	this->ramSpeed = this->speedForwards;
	this->angleY = this->contactAngle;
	this->animationLocked = 1;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 6, 0);
	return 0;
}

// Same copy of the speed as TiredRamHitA3, here between the two timers.
// Address: 0x00094780
// Status: matching
int CPlayer::ResetRamTired() {
	this->speedForwards = this->params->speedLimit;
	this->ramTimer = 0x3C;
	this->ramSpeed = this->speedForwards;
	this->tiredTimer = 0xB4;
	PassBall(this->contactController, this->contactTeam);
	dealDamage_MAYBE(this->stats->damageRam, 1, 6, 0);
	return 0;
}

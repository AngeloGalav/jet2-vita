/* JSRF Decompilation: JSRF/Event/CEventPlayer.cpp
The CEventPlayer object (vtable 0x001C4BA8, id 0x1DDD), 0x0001E4D0-0x000239C9: the actor constructor, the
constructor, destructor and end of the event, the animation helpers the update uses (the curve lookup,
the key search, the path interpolation), the per actor steps, the loader, the depth sort of the visible
actors, the draw (slot 6), the loader LoadEvent and the update (slot 4). The destructor is at 0x00022990
and the scalar deleting destructor at 0x00023380 is generated with the vtable by the constructor.
*/

#include "EventPlayerTypes.hpp"
#include "CEventCamera.hpp"   // CEventCamera
#include "../Stage/CStageRegions.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Input/PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Core/TickRate.hpp"
#include <stdlib.h>
#include "../Files/FileTypeReaders.hpp"
// The event player reads the scene EventInfo made, member for member, whatever the size of a pointer
#include <stddef.h>
static_assert(offsetof(EventData, eventId) == offsetof(EventInfo, id), "EventData::eventId is not EventInfo::id");
static_assert(offsetof(EventData, frameCount) == offsetof(EventInfo, duration), "EventData::frameCount is not EventInfo::duration");
static_assert(offsetof(EventData, language) == offsetof(EventInfo, language), "EventData::language is not EventInfo::language");
static_assert(offsetof(EventData, useFrom) == offsetof(EventInfo, useFrom), "EventData::useFrom is not EventInfo::useFrom");
static_assert(offsetof(EventData, entityCount) == offsetof(EventInfo, actorCnt), "EventData::entityCount is not EventInfo::actorCnt");
static_assert(offsetof(EventData, records) == offsetof(EventInfo, actors), "EventData::records is not EventInfo::actors");
static_assert(offsetof(EventData, pathPointCount) == offsetof(EventInfo, pathPointCounts), "EventData::pathPointCount is not EventInfo::pathPointCounts");
static_assert(offsetof(EventData, pathEased) == offsetof(EventInfo, pathEased), "EventData::pathEased is not EventInfo::pathEased");
static_assert(offsetof(EventData, pathTilts) == offsetof(EventInfo, pathTilts), "EventData::pathTilts is not EventInfo::pathTilts");
static_assert(offsetof(EventData, pathPoints) == offsetof(EventInfo, pathPoints), "EventData::pathPoints is not EventInfo::pathPoints");
static_assert(offsetof(EventData, pathValues) == offsetof(EventInfo, pathValues), "EventData::pathValues is not EventInfo::pathValues");
static_assert(offsetof(EventData, curves) == offsetof(EventInfo, curves), "EventData::curves is not EventInfo::curves");
static_assert(offsetof(EventData, resourceFileCount) == offsetof(EventInfo, resourceFileCnt), "EventData::resourceFileCount is not EventInfo::resourceFileCnt");
static_assert(offsetof(EventData, resources) == offsetof(EventInfo, resources), "EventData::resources is not EventInfo::resources");
static_assert(offsetof(EventData, hasResources) == offsetof(EventInfo, kindCnt), "EventData::hasResources is not EventInfo::kindCnt");
static_assert(offsetof(EventData, moverFlags) == offsetof(EventInfo, moverFlags), "EventData::moverFlags is not EventInfo::moverFlags");
static_assert(offsetof(EventData, hidesOtherParts) == offsetof(EventInfo, hidesOtherParts), "EventData::hidesOtherParts is not EventInfo::hidesOtherParts");
static_assert(offsetof(EventData, drawMode_MAYBE) == offsetof(EventInfo, drawMode_MAYBE), "EventData::drawMode_MAYBE is not EventInfo::drawMode_MAYBE");
static_assert(offsetof(EventData, textureKeyKind) == offsetof(EventInfo, textureKeyKind), "EventData::textureKeyKind is not EventInfo::textureKeyKind");
static_assert(offsetof(EventData, shaderMode_MAYBE) == offsetof(EventInfo, shaderMode_MAYBE), "EventData::shaderMode_MAYBE is not EventInfo::shaderMode_MAYBE");
static_assert(offsetof(EventData, playerSlot) == offsetof(EventInfo, playerSlot), "EventData::playerSlot is not EventInfo::playerSlot");
static_assert(offsetof(EventData, hasExtraPart) == offsetof(EventInfo, hasExtraPart), "EventData::hasExtraPart is not EventInfo::hasExtraPart");
static_assert(offsetof(EventData, updateFlags) == offsetof(EventInfo, updateFlags), "EventData::updateFlags is not EventInfo::updateFlags");
static_assert(offsetof(EventData, characterIds) == offsetof(EventInfo, characterIds), "EventData::characterIds is not EventInfo::characterIds");
static_assert(offsetof(EventData, names) == offsetof(EventInfo, kindNames), "EventData::names is not EventInfo::kindNames");
static_assert(offsetof(EventData, partCount) == offsetof(EventInfo, partCount), "EventData::partCount is not EventInfo::partCount");
static_assert(offsetof(EventData, parts) == offsetof(EventInfo, parts), "EventData::parts is not EventInfo::parts");
static_assert(offsetof(EventData, extraParts) == offsetof(EventInfo, extraParts), "EventData::extraParts is not EventInfo::extraParts");
static_assert(offsetof(EventData, firstLookModels) == offsetof(EventInfo, lookModels), "EventData::firstLookModels is not EventInfo::lookModels");
static_assert(offsetof(EventData, sceneAnimations) == offsetof(EventInfo, sceneAnimations), "EventData::sceneAnimations is not EventInfo::sceneAnimations");
static_assert(offsetof(EventData, lineCounts) == offsetof(EventInfo, lineCounts), "EventData::lineCounts is not EventInfo::lineCounts");
static_assert(offsetof(EventData, textIds) == offsetof(EventInfo, textIds), "EventData::textIds is not EventInfo::textIds");
static_assert(offsetof(EventData, lineStyles) == offsetof(EventInfo, lineStyles), "EventData::lineStyles is not EventInfo::lineStyles");
static_assert(offsetof(EventData, secondBoxFlags) == offsetof(EventInfo, secondBoxFlags), "EventData::secondBoxFlags is not EventInfo::secondBoxFlags");
static_assert(offsetof(EventData, lineWaits) == offsetof(EventInfo, lineWaits), "EventData::lineWaits is not EventInfo::lineWaits");
static_assert(offsetof(EventData, pageFrames) == offsetof(EventInfo, pageFrames), "EventData::pageFrames is not EventInfo::pageFrames");
static_assert(offsetof(EventData, charDelay) == offsetof(EventInfo, charDelay), "EventData::charDelay is not EventInfo::charDelay");
static_assert(offsetof(EventData, showBars) == offsetof(EventInfo, showBars), "EventData::showBars is not EventInfo::showBars");
static_assert(offsetof(EventData, texts) == offsetof(EventInfo, texts), "EventData::texts is not EventInfo::texts");
static_assert(offsetof(EventData, fades) == offsetof(EventInfo, fadeCnt), "EventData::fades is not EventInfo::fadeCnt");
static_assert(offsetof(EventData, soundList) == offsetof(EventInfo, soundCnt), "EventData::soundList is not EventInfo::soundCnt");
static_assert(offsetof(EventData, effectFiles) == offsetof(EventInfo, effectFiles), "EventData::effectFiles is not EventInfo::effectFiles");
static_assert(sizeof(EventEntityRecord) == sizeof(Actor), "EventEntityRecord is not Actor");
static_assert(offsetof(EventEntityRecord, unused_0x00) == offsetof(Actor, type_MAYBE), "EventEntityRecord::unused_0x00 is not Actor::type_MAYBE");
static_assert(offsetof(EventEntityRecord, kind) == offsetof(Actor, kind), "EventEntityRecord::kind is not Actor::kind");
static_assert(offsetof(EventEntityRecord, hasPlayerModel) == offsetof(Actor, hasPlayerModel), "EventEntityRecord::hasPlayerModel is not Actor::hasPlayerModel");
static_assert(offsetof(EventEntityRecord, pathCount) == offsetof(Actor, pathCnt), "EventEntityRecord::pathCount is not Actor::pathCnt");
static_assert(offsetof(EventEntityRecord, pathIds) == offsetof(Actor, pathIndices), "EventEntityRecord::pathIds is not Actor::pathIndices");
static_assert(offsetof(EventEntityRecord, pathStart) == offsetof(Actor, pathStartFrames), "EventEntityRecord::pathStart is not Actor::pathStartFrames");
static_assert(offsetof(EventEntityRecord, pathEnd) == offsetof(Actor, pathEndFrames), "EventEntityRecord::pathEnd is not Actor::pathEndFrames");
static_assert(offsetof(EventEntityRecord, resourceCount) == offsetof(Actor, animationCnt), "EventEntityRecord::resourceCount is not Actor::animationCnt");
static_assert(offsetof(EventEntityRecord, resources) == offsetof(Actor, animationIds), "EventEntityRecord::resources is not Actor::animationIds");
static_assert(offsetof(EventEntityRecord, resourceStart) == offsetof(Actor, animationStartFrames), "EventEntityRecord::resourceStart is not Actor::animationStartFrames");
static_assert(offsetof(EventEntityRecord, resourceEnd) == offsetof(Actor, animationEndFrames), "EventEntityRecord::resourceEnd is not Actor::animationEndFrames");
static_assert(offsetof(EventEntityRecord, resourceLoop) == offsetof(Actor, animationLoops), "EventEntityRecord::resourceLoop is not Actor::animationLoops");
static_assert(offsetof(EventEntityRecord, resourceLength) == offsetof(Actor, animationLengths), "EventEntityRecord::resourceLength is not Actor::animationLengths");
static_assert(offsetof(EventEntityRecord, resourceRandom) == offsetof(Actor, animationRandomStarts), "EventEntityRecord::resourceRandom is not Actor::animationRandomStarts");
static_assert(offsetof(EventEntityRecord, resourceSpeed) == offsetof(Actor, animationSpeeds), "EventEntityRecord::resourceSpeed is not Actor::animationSpeeds");
static_assert(offsetof(EventEntityRecord, sceneCount) == offsetof(Actor, sceneCnt), "EventEntityRecord::sceneCount is not Actor::sceneCnt");
static_assert(offsetof(EventEntityRecord, sceneStart) == offsetof(Actor, sceneStartFrames), "EventEntityRecord::sceneStart is not Actor::sceneStartFrames");
static_assert(offsetof(EventEntityRecord, sceneEnd) == offsetof(Actor, sceneEndFrames), "EventEntityRecord::sceneEnd is not Actor::sceneEndFrames");
static_assert(offsetof(EventEntityRecord, sceneFlags) == offsetof(Actor, sceneFlags), "EventEntityRecord::sceneFlags is not Actor::sceneFlags");
static_assert(offsetof(EventEntityRecord, sceneFrame) == offsetof(Actor, sceneFrames), "EventEntityRecord::sceneFrame is not Actor::sceneFrames");
static_assert(offsetof(EventEntityRecord, sceneParent) == offsetof(Actor, sceneParents), "EventEntityRecord::sceneParent is not Actor::sceneParents");
static_assert(offsetof(EventEntityRecord, scenePosition) == offsetof(Actor, scenePositions), "EventEntityRecord::scenePosition is not Actor::scenePositions");
static_assert(offsetof(EventEntityRecord, sceneAngle) == offsetof(Actor, sceneAngles), "EventEntityRecord::sceneAngle is not Actor::sceneAngles");
static_assert(offsetof(EventEntityRecord, sceneSpeed) == offsetof(Actor, sceneSpeeds), "EventEntityRecord::sceneSpeed is not Actor::sceneSpeeds");
static_assert(offsetof(EventEntityRecord, followCount) == offsetof(Actor, followCnt), "EventEntityRecord::followCount is not Actor::followCnt");
static_assert(offsetof(EventEntityRecord, followStart) == offsetof(Actor, followStartFrames), "EventEntityRecord::followStart is not Actor::followStartFrames");
static_assert(offsetof(EventEntityRecord, followEnd) == offsetof(Actor, followEndFrames), "EventEntityRecord::followEnd is not Actor::followEndFrames");
static_assert(offsetof(EventEntityRecord, followActor) == offsetof(Actor, followActorIndices), "EventEntityRecord::followActor is not Actor::followActorIndices");
static_assert(offsetof(EventEntityRecord, followOffset) == offsetof(Actor, followOffsets), "EventEntityRecord::followOffset is not Actor::followOffsets");
static_assert(offsetof(EventEntityRecord, turnCount) == offsetof(Actor, turnCnt), "EventEntityRecord::turnCount is not Actor::turnCnt");
static_assert(offsetof(EventEntityRecord, turnValues) == offsetof(Actor, turnValues), "EventEntityRecord::turnValues is not Actor::turnValues");
static_assert(offsetof(EventEntityRecord, turnKeys) == offsetof(Actor, turnKeys), "EventEntityRecord::turnKeys is not Actor::turnKeys");
static_assert(offsetof(EventEntityRecord, turnEased) == offsetof(Actor, turnEased), "EventEntityRecord::turnEased is not Actor::turnEased");
static_assert(offsetof(EventEntityRecord, angleCount) == offsetof(Actor, angleCnt), "EventEntityRecord::angleCount is not Actor::angleCnt");
static_assert(offsetof(EventEntityRecord, angleValues) == offsetof(Actor, angleValues), "EventEntityRecord::angleValues is not Actor::angleValues");
static_assert(offsetof(EventEntityRecord, angleKeys) == offsetof(Actor, angleKeys), "EventEntityRecord::angleKeys is not Actor::angleKeys");
static_assert(offsetof(EventEntityRecord, angleEased) == offsetof(Actor, angleEased), "EventEntityRecord::angleEased is not Actor::angleEased");
static_assert(offsetof(EventEntityRecord, fovCount) == offsetof(Actor, fovCnt), "EventEntityRecord::fovCount is not Actor::fovCnt");
static_assert(offsetof(EventEntityRecord, fovValues) == offsetof(Actor, fovValues), "EventEntityRecord::fovValues is not Actor::fovValues");
static_assert(offsetof(EventEntityRecord, fovKeys) == offsetof(Actor, fovKeys), "EventEntityRecord::fovKeys is not Actor::fovKeys");
static_assert(offsetof(EventEntityRecord, fovEased) == offsetof(Actor, fovEased), "EventEntityRecord::fovEased is not Actor::fovEased");
static_assert(offsetof(EventEntityRecord, cues.count) == offsetof(Actor, cueCnt), "EventEntityRecord::cues.count is not Actor::cueCnt");
static_assert(offsetof(EventEntityRecord, cues.start) == offsetof(Actor, cueStartFrames), "EventEntityRecord::cues.start is not Actor::cueStartFrames");
static_assert(offsetof(EventEntityRecord, cues.stop) == offsetof(Actor, cueStopFrames), "EventEntityRecord::cues.stop is not Actor::cueStopFrames");
static_assert(offsetof(EventEntityRecord, cues.sound) == offsetof(Actor, cueSounds), "EventEntityRecord::cues.sound is not Actor::cueSounds");
static_assert(offsetof(EventEntityRecord, cues.volume) == offsetof(Actor, cueVolumes), "EventEntityRecord::cues.volume is not Actor::cueVolumes");
static_assert(offsetof(EventEntityRecord, cues.position) == offsetof(Actor, cuePositions), "EventEntityRecord::cues.position is not Actor::cuePositions");
static_assert(offsetof(EventEntityRecord, cues.model) == offsetof(Actor, cueModels), "EventEntityRecord::cues.model is not Actor::cueModels");
static_assert(offsetof(EventEntityRecord, cues.part) == offsetof(Actor, cueParts), "EventEntityRecord::cues.part is not Actor::cueParts");
static_assert(offsetof(EventEntityRecord, lookCount) == offsetof(Actor, lookCnt), "EventEntityRecord::lookCount is not Actor::lookCnt");
static_assert(offsetof(EventEntityRecord, lookFrame) == offsetof(Actor, lookFrames), "EventEntityRecord::lookFrame is not Actor::lookFrames");
static_assert(offsetof(EventEntityRecord, lookSlot) == offsetof(Actor, lookSlots), "EventEntityRecord::lookSlot is not Actor::lookSlots");
static_assert(offsetof(EventEntityRecord, lookValue) == offsetof(Actor, lookValues), "EventEntityRecord::lookValue is not Actor::lookValues");
static_assert(offsetof(EventEntityRecord, effects.count) == offsetof(Actor, effectCnt), "EventEntityRecord::effects.count is not Actor::effectCnt");
static_assert(offsetof(EventEntityRecord, effects.start) == offsetof(Actor, effectStartFrames), "EventEntityRecord::effects.start is not Actor::effectStartFrames");
static_assert(offsetof(EventEntityRecord, effects.stop) == offsetof(Actor, effectStopFrames), "EventEntityRecord::effects.stop is not Actor::effectStopFrames");
static_assert(offsetof(EventEntityRecord, effects.kind) == offsetof(Actor, effectKinds), "EventEntityRecord::effects.kind is not Actor::effectKinds");
static_assert(offsetof(EventEntityRecord, effects.model) == offsetof(Actor, effectModels), "EventEntityRecord::effects.model is not Actor::effectModels");
static_assert(offsetof(EventEntityRecord, effects.part) == offsetof(Actor, effectParts), "EventEntityRecord::effects.part is not Actor::effectParts");
static_assert(offsetof(EventEntityRecord, effects.position) == offsetof(Actor, effectPositions), "EventEntityRecord::effects.position is not Actor::effectPositions");
static_assert(offsetof(EventEntityRecord, effects.direction) == offsetof(Actor, effectDirections), "EventEntityRecord::effects.direction is not Actor::effectDirections");
static_assert(offsetof(EventEntityRecord, voiceCount) == offsetof(Actor, voiceCnt), "EventEntityRecord::voiceCount is not Actor::voiceCnt");
static_assert(offsetof(EventEntityRecord, voiceStart) == offsetof(Actor, voiceStartFrames), "EventEntityRecord::voiceStart is not Actor::voiceStartFrames");
static_assert(offsetof(EventEntityRecord, voiceStop) == offsetof(Actor, voiceStopFrames), "EventEntityRecord::voiceStop is not Actor::voiceStopFrames");
static_assert(offsetof(EventEntityRecord, voiceAnimation) == offsetof(Actor, voiceAnimations), "EventEntityRecord::voiceAnimation is not Actor::voiceAnimations");

// The event above 60 Hz. this->frame is counted on the 60 Hz frames, and everything that happens on a frame (sounds,
// effects, looks, voices, fades, subtitles, the end) is tested against it there, once, in the order it always was.
// What is shown is sampled every tick: the actors and the camera of the frame the last 60 Hz frame showed, taken
// s_part of the way to the next frame's. The way from one frame to the next is a straight line between the two
// frames' samples, so a tick never shows anything the two frames do not hold between them, and a step that is a cut
// (CameraJumps) is not divided: the cut comes whole, on its frame.
static int s_shown = -1;     // the frame the last 60 Hz frame showed (-1 before the first)
static int s_before = -1;    // the frame the 60 Hz frame before it showed
static float s_part;         // how far this tick is past s_shown (0 on a 60 Hz frame, and while the event stays on a frame)
static BOOL s_moving;        // the event goes on to the next frame
#ifdef PORT_DEV
BOOL DevMenuGoing();
#endif
static BOOL s_skip;          // a press that skips the event, kept from the tick it came on to the frame that ends it
static int s_at;             // the frame PlaceEventCamera places the camera of

BOOL CameraJumps(D3DVECTOR * from, D3DVECTOR * to, D3DVECTOR * before, D3DVECTOR * after);   // CEventCamera.cpp

// The frame of the event being played, with the part of a frame the ticks since have covered (for what an event
// moves and other files pose)
float EventPlayerFrame() {
	return s_shown < 0 ? 0.0f : (float)s_shown + s_part;
}

// An angle the part of the way from one frame's to the next's, the short way round
static int AnglePart(int from, int to) {
	return from + (int)((float)(short)(to - from) * s_part);
}

// Whether a value's step from one frame to the next is a jump: over `least`, and several times the steps around it
static BOOL ValueJumps(int from, int to, int before, int after, int least) {
	int step = abs((short)(to - from));
	int around = abs((short)(from - before));
	int next = abs((short)(after - to));
	if (next > around) {
		around = next;
	}
	return step > least && step > around * 3;
}

// Address: 0x0001E4D0
// Status: matching
// The three zeros are a loop: written as three stores (or memset), VC7 moves the
// store of slot_MAYBE after them.
EventEntity::EventEntity(EventEntityRecord * record) {
	memset(this, 0, sizeof(EventEntity));
	this->record = record;
	this->slot_MAYBE = -1;
	for (int i = 0; i < 3; i++) {
		this->look.value[i] = 0;
	}
	this->voiceHold_MAYBE = -1;
	this->voiceLine = -1;
	this->modelState = -1;
	this->drawPhase = 8;
	this->effectFrame = g_fRng.get() * 15.0f;
}

// Address: 0x0001E540
// Status: matching
CEventPlayer::CEventPlayer(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, int eventId) :
	CActBase(lpParent, ActID, ActFlag) {
	memset(&this->flags_MAYBE, 0, sizeof(CEventPlayer) - sizeof(CActBase));
	this->eventId = eventId;
	this->line = -1;
	EndWindow(0);
	EndWindow(1);
	EndWindow(2);
	EndWindow(3);
	EndWindow(4);
	EndWindow(5);
	this->frame = g_eventMappings[findInEventMappingArray(eventId)].values[1];
}

// Address: 0x00023380
// Status: matching
// CEventPlayer::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000233A0
// Status: matching
// Loads the event: the data record, the buffers of the depth sort, the row of
// the event in the event table, the bars of the text display, then what each
// actor allocates.
void CEventPlayer::LoadEvent() {
	D3DVECTOR from = { 0.0f, 0.0f, 0.0f };
	D3DVECTOR to = { 0.0f, 0.0f, -1.0f };
	CEventCamera * camera = (CEventCamera *)g_lpActMan->GetAction(eACTID_EVENTCHILD1);
	this->LoadEventData(FileGet(eFILETYPE_EVENT, this->eventId, 0, 0));
	if (this->data->entityCount > 0) {
		this->depths = new float[this->data->entityCount];
		this->order = new int[this->data->entityCount];
	}
	this->index = 0;
	while (g_eventMappings[this->index].id != this->eventId) {
		this->index++;
	}
	EventSounds * sounds = &this->data->soundList;
	StopVoiceLines();
	if (sounds->count > 0) {
		RestartVoiceStream(FALSE, *sounds->list);
	}
	CActBase * display = g_lpActMan->GetAction(eACTID_SCREENBARS);
	if (this->data->lineCounts[this->data->language] != NULL) {
		if (this->data->showBars != 0 && display == NULL) {
			new CScreenBars(g_lpActMan->GetAction(eACTID_MISSION), eACTID_SCREENBARS, (eACTFLAG)4, 0, 1.5f, 0);
			SetBarsFrames(30.0f);
			SetBarsTarget(1);
		}
		this->lineWait = *this->data->lineWaits[this->data->language] - 1;
		if (this->lineWait < 0) {
			this->lineWait = 0;
		}
	} else if (display == NULL) {
		new CScreenBars(g_lpActMan->GetAction(eACTID_MISSION), eACTID_SCREENBARS, (eACTFLAG)4, 0, 1.5f, 0);
		SetBarsFrames(30.0f);
		SetBarsTarget(1);
	}
	camera->SetFrom(&from);
	camera->SetTo(&to);
	camera->SetDrawChildren(0);
	for (UINT i = 0; i < this->data->entityCount; i++) {
		if (this->entities[i]->record->effects.count != 0) {
			this->entities[i]->effectHandles = new int[this->entities[i]->record->effects.count];
		}
		if (this->entities[i]->record->cues.count != 0) {
			this->entities[i]->soundHandles = new int[this->entities[i]->record->cues.count];
		}
	}
	camera->SetUseFrom(this->data->useFrom);
	if (this->data->keepOtherUseFrom_MAYBE == 0) {
		CEventCamera * other = (CEventCamera *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
		if (other != NULL) {
			other->SetUseFrom(0);
		}
	}
	this->PatchActors();
	for (UINT i = 0; i < this->data->entityCount; i++) {
		if (this->data->hasResources > 0 && this->data->moverFlags[this->entities[i]->record->kind] != 0 &&
		    this->entities[i]->record->resourceCount > 0) {
			this->entities[i]->blendedPose = NewAnimation((Motion *)this->data->resources[*this->entities[i]->record->resources], 1);
		}
	}
	for (UINT i = 0; i < this->data->entityCount; i++) {
		if (i >= 2 && this->data->moverFlags[this->entities[i]->record->kind] != 0) {
			(this->*g_loadMovers[this->entities[i]->mover])(i);
		}
	}
}

// Places the event's camera for this tick: the shown frame's, and between 60 Hz frames taken s_part of the way to the
// next frame's. A step that is a cut (the eye or the target far from where the frames around have it, or the field of
// view or the roll jumping) is not divided: the camera stays on the shown frame until the cut's own.
static void PlaceCameraTick(CEventPlayer * event) {
	CEventCamera * camera = (CEventCamera *)g_lpActMan->GetAction(eACTID_EVENTCHILD1);
	if (s_part <= 0.0f) {
		s_at = s_shown;
		event->PlaceEventCamera();
		return;
	}
	// the frame before the shown one, the two after it, and the shown one last (it is what a cut leaves in place)
	int frames[4] = { s_shown > 0 ? s_shown - 1 : s_shown, s_shown + 1,
	                  s_shown + 2 < event->data->frameCount ? s_shown + 2 : s_shown + 1, s_shown };
	D3DVECTOR from[4];
	D3DVECTOR to[4];
	int angle[4];
	int fov[4];
	for (int i = 0; i < 4; i++) {
		s_at = frames[i];
		event->PlaceEventCamera();
		from[i] = camera->from;
		to[i] = camera->to;
		angle[i] = camera->angle;
		fov[i] = camera->fov;
	}
	if (CameraJumps(&from[3], &from[1], &from[0], &from[2]) || CameraJumps(&to[3], &to[1], &to[0], &to[2])
		|| ValueJumps(fov[3], fov[1], fov[0], fov[2], 0x200) || ValueJumps(angle[3], angle[1], angle[0], angle[2], 0x400)) {
		return;
	}
	D3DVECTOR point;
	point.x = from[3].x + (from[1].x - from[3].x) * s_part;
	point.y = from[3].y + (from[1].y - from[3].y) * s_part;
	point.z = from[3].z + (from[1].z - from[3].z) * s_part;
	camera->SetFrom(&point);
	point.x = to[3].x + (to[1].x - to[3].x) * s_part;
	point.y = to[3].y + (to[1].y - to[3].y) * s_part;
	point.z = to[3].z + (to[1].z - to[3].z) * s_part;
	camera->SetTo(&point);
	camera->SetAngle(AnglePart(angle[3], angle[1]));
	camera->SetFov(AnglePart(fov[3], fov[1]));
}

// Address: 0x00023790
// Status: matching
// Loads the event when its file is there, waits for the sound, then plays it:
// steps every actor, the camera and the text, and ends the event when the
// last frame has been shown or the player presses a button for an event seen
// before.
void CEventPlayer::Exec0Event() {
	TICK_EVERY(this);
	CEventCamera * camera = (CEventCamera *)g_lpActMan->GetAction(eACTID_EVENTCHILD1);
	D3DVECTOR from = { 0.0f, 0.0f, 0.0f };
	D3DVECTOR to = { 0.0f, 0.0f, -1.0f };
	switch (this->state) {
	case 2:
		if (g_frame) {
			s_before = s_shown;
			s_shown = this->frame;
			s_part = 0.0f;
		} else {
			if (s_shown < 0) {
				break;   // the event starts on a 60 Hz frame
			}
			if (s_moving) {
				s_part += g_step;
				if (s_part > 1.0f) {
					s_part = 1.0f;
				}
			}
		}
		this->StepActors();
		for (UINT i = 0; i < this->data->entityCount; i++) {
			this->StepPlayerActor(i);
			this->UpdateLooks(i);
			this->RunEffectCues(i);
			this->RunSoundCues(i);
			if (i >= 2 && this->data->updateFlags[this->entities[i]->record->kind] > 0) {
				(this->*g_updateMovers[this->entities[i]->mover])(i);
			}
		}
		if (!g_frame) {
			PlaceCameraTick(this);
		} else {
			int playing = this->StepSubtitles();
			PlaceCameraTick(this);
			this->StartScreenFades();
			this->UpdateSoundList();
			s_moving = FALSE;
			if (this->frame < this->data->frameCount - 1) {
				if (this->frameHold == 0) {
					this->frame++;
					s_moving = TRUE;
				}
			} else {
				int finished = GetWindowState(this->textBox);
				if (playing != 0 && finished == 0 && GetVoiceLineState(0) == 0 && GetVoiceLineState(1) == 0) {
					this->endEvent_MAYBE();
					return;
				}
			}
		}
		// a press on any tick skips the event; it ends on the next 60 Hz frame, as every end of it does (what it frees
		// is still drawn until the frame's end deletes it)
		if (g_SaveData.GetEventSeen(this->eventId) && (g_activeControllerInput_MAYBE.pressedButtonMask & 5)) {
			s_skip = TRUE;
		}
#ifdef PORT_DEV
		if (DevMenuGoing()) s_skip = TRUE;   // port: the test builds' menu (Menu/DevMenu.cpp) leaves the mission
#endif
		if (g_frame && (HostSkipEvent(g_activeControllerInput_MAYBE.heldButtonMask & 1) || s_skip)) {
			this->endEvent_MAYBE();
		}
		break;
	case 1:
		if (!g_frame) {
			break;
		}
		if (GetVoiceLineState(0) == 2) {
			this->state = 2;
		}
		camera->SetFrom(&from);
		camera->SetTo(&to);
		camera->SetDrawChildren(0);
		break;
	case 0:
		if (!g_frame) {
			break;
		}
		if (FileCheck(eFILETYPE_EVENT, this->eventId)) {
			this->LoadEvent();
			s_shown = -1;
			s_before = -1;
			s_part = 0.0f;
			s_moving = FALSE;
			s_skip = FALSE;
			if (this->data->soundList.count != 0) {
				if (this->eventId < 200 || this->eventId >= 0x118) {
					FadeStream(0, 0, 0.95f, 0x3C);
				}
				this->state = 1;
			} else {
				this->state = 2;
			}
		}
		break;
	}
}

// Address: 0x0001E600
// Status: matching
// Patches the actors by the name of their model: the stage object file for
// the armoured car, the second state for the yakuza, and the draw mode or
// mover of the light and wind effects.
void CEventPlayer::PatchActors() {
	EventData * data = this->data;
	for (UINT i = 0; i < data->hasResources; i++) {
		if (data->updateFlags[i] == 1 && strstr(data->names[i], "gosousha_run.mdb") != NULL) {
			data->parts[i]->object[0]->stage1Key = (DWORD)(size_t)FileGet(eFILETYPE_STAGEOBJ, 0, 0, 4);
		}
	}
	for (UINT i = 0; i < data->hasResources; i++) {
		if (data->updateFlags[i] == 1 && strstr(data->names[i], "dl_01_yakuza_.mdb") != NULL) {
			data->textureKeyKind[i] = 2;
			data->parts[i]->object[0]->stage1Key = 2;
		}
	}
	for (UINT i = 2; i < data->entityCount; i++) {
		EventEntity * entity = this->entities[i];
		if (strstr(data->names[entity->record->kind], "_sl_03_ori_.mdb") != NULL) {
			entity->drawPhase = 0xD;
		}
	}
	for (UINT i = 2; i < data->entityCount; i++) {
		EventEntity * entity = this->entities[i];
		if (strstr(data->names[entity->record->kind], "e_searchlight_light.mdb") != NULL) {
			entity->drawPhase = 0xD;
		}
	}
	for (UINT i = 2; i < data->entityCount; i++) {
		EventEntity * entity = this->entities[i];
		if (strstr(data->names[entity->record->kind], "e_tower_wind.mdb") != NULL) {
			entity->drawPhase = 0xD;
		}
	}
	for (UINT i = 2; i < data->entityCount; i++) {
		EventEntity * entity = this->entities[i];
		if (strstr(data->names[entity->record->kind], "ntank_break_eye.mdb") != NULL) {
			entity->drawPhase = 0xD;
		}
	}
	for (UINT i = 2; i < data->entityCount; i++) {
		if (strstr(data->names[this->entities[i]->record->kind], "gosousha_run.mdb") != NULL) {
			this->entities[i]->mover = 0x19;
		}
	}
	for (UINT i = 2; i < data->entityCount; i++) {
		if (strstr(data->names[this->entities[i]->record->kind], "slight.mdb") != NULL) {
			this->entities[i]->mover = 0x1A;
		}
	}
}

// Address: 0x0001E8C0
// Status: matching
// Ends the event: marks it seen, fades the screen, frees what the actors
// and the depth sort allocated and the text display, and deletes the event
// objects.
void CEventPlayer::endEvent_MAYBE() {
	g_SaveData.SetEventSeen(this->data->eventId);
	FadeStream(0, 0, 1.0f, 0x3C);
	for (UINT i = 0; i < this->data->entityCount; i++) {
		for (UINT j = 0; j < this->entities[i]->record->effects.count; j++) {
			int handle = this->entities[i]->effectHandles[j];
			if (handle > 0) {
				EndEffect(handle);
			}
		}
	}
	for (UINT i = 0; i < this->data->entityCount; i++) {
		if (this->entities[i]->soundHandles != NULL) {
			delete this->entities[i]->soundHandles;
		}
		if (this->entities[i]->effectHandles != NULL) {
			delete this->entities[i]->effectHandles;
		}
	}
	g_lpActMan->setEventNextFrame(FALSE);
	EndWindow(5);
	if (this->order != NULL) {
		delete this->order;
	}
	if (this->depths != NULL) {
		delete this->depths;
	}
	CActBase * display;
	if (this->data->lineCounts[this->data->language] != NULL) {
		if (this->data->showBars != 0) {
			display = g_lpActMan->GetAction(eACTID_SCREENBARS);
			if (display != NULL) {
				display->SetDelete(display);
				display->SetDeleteChild(display->m_lpChild);
			}
		}
	} else {
		display = g_lpActMan->GetAction(eACTID_SCREENBARS);
		if (display != NULL) {
			display->SetDelete(display);
			display->SetDeleteChild(display->m_lpChild);
		}
	}
	this->SetDelete(this);
	this->SetDeleteChild(this->m_lpChild);
	CActBase * event = g_lpActMan->GetAction(eACTID_EVENT);
	if (event != NULL) {
		event->SetDelete(event);
		event->SetDeleteChild(event->m_lpChild);
	}
}

// Address: 0x0001EAA0
// Status: matching
// The key pointers are taken from this->data->curves[curve] inside the loop
// (VC7 hoists and unrolls it by 9); a keys local loads the curve index first.
// Maps a parameter through a curve of the event data: the value between the
// two keys around it, 0 and 1 stay as they are.
float CEventPlayer::MapThroughCurve(int curve, float t) {
	if (t == 0.0f || t == 1.0f) {
		return t;
	}
	EaseKey * prev;
	EaseKey * cur;
	for (UINT i = 1; i < 100; i++) {
		prev = &this->data->curves[curve][i - 1];
		cur = &this->data->curves[curve][i];
		if (cur->x > t) {
			break;
		}
	}
	return sub_scale_add(prev->y, cur->y, (t - prev->x) / (cur->x - prev->x));
}

// Address: 0x0001EBE0
// Status: matching
// Finds the segment of an actor that covers a frame: kind 1 a follow
// segment, 2 a scene segment (only with useScene), 0 a path segment. Between
// segments it takes the latest one that has ended: the follow or the path
// segment, whichever ended last.
int CEventPlayer::FindSegment(int entity, UINT frame, int useScene, UINT * kind) {
	EventEntityRecord * record = this->entities[entity]->record;
	UINT i;
	for (i = 0; i < record->followCount; i++) {
		if (record->followStart[i] <= frame && frame <= record->followEnd[i]) {
			*kind = 1;
			return i;
		}
	}
	if (useScene != 0) {
		for (i = 0; i < record->sceneCount; i++) {
			if (record->sceneStart[i] <= frame && frame <= record->sceneEnd[i]) {
				*kind = 2;
				return i;
			}
		}
	}
	UINT pathCount = record->pathCount;
	for (i = 0; i < pathCount; i++) {
		if (record->pathStart[i] <= frame && frame <= record->pathEnd[i]) {
			*kind = 0;
			return i;
		}
	}
	UINT followEnded = 0;
	int followIndex = -1;
	for (i = 0; i < record->followCount; i++) {
		UINT end = record->followEnd[i];
		if (followEnded < end && (int)end <= (int)frame) {
			followEnded = end;
			followIndex = i;
		}
	}
	int pathIndex = -1;
	UINT pathEnded = 0;
	for (i = 0; i < pathCount; i++) {
		UINT end = record->pathEnd[i];
		if (pathEnded < end && (int)end <= (int)frame) {
			pathEnded = end;
			pathIndex = i;
		}
	}
	int clamp = 0;
	if (followIndex < 0) {
		*kind = 0;
		clamp = 1;
	} else {
		if (pathIndex < 0) {
			*kind = 1;
			return followIndex;
		}
		if (followEnded >= pathEnded) {
			*kind = 1;
			return followIndex;
		}
		*kind = 0;
	}
	if (clamp == 0) {
		return pathIndex;
	}
	if (pathIndex < 0) {
		pathIndex = 0;
	}
	return pathIndex;
}

// Address: 0x0001ED60
// Status: matching
// Finds the (at most two) resources of an actor that play at a frame.
// The limit of two is part of the loop condition: as an early return in the
// body, VC7 pushes ebx in the prologue instead of on the loop path only.
int CEventPlayer::FindResources(int entity, UINT frame, int * out) {
	EventEntityRecord * record = this->entities[entity]->record;
	if (record->resourceCount <= 0) {
		return 0;
	}
	out[1] = -1;
	out[0] = -1;
	UINT found = 0;
	for (UINT i = 0; i < record->resourceCount && found < 2; i++) {
		if (record->resourceStart[i] <= frame && frame <= record->resourceEnd[i]) {
			out[found++] = i;
		}
	}
	return found;
}

// Address: 0x0001EDD0
// Status: matching
// Samples a scene segment of an actor: plays the scene animation at the
// segment's frame, turned by the segment's angle and placed at its position
// (or at the position of another actor), and keeps the five values the
// animation returns after the position for the camera.
void CEventPlayer::SampleScene(int entity, int index, int frame, D3DVECTOR * out) {
	EventEntityRecord * record = this->entities[entity]->record;
	this->sceneFlags = record->sceneFlags[index];
	PushIdentityMatrix();
	int pathId;
	DWORD value;
	D3DVECTOR parentPosition;
	D3DVECTOR parentDirection;
	CameraBlock result;
	CameraBlock in;
	D3DVECTOR * origin;
	UINT parent = record->sceneParent[index];
	if (parent == 0) {
		origin = &record->scenePosition[index];
	} else if (parent < this->data->entityCount) {
		if (this->SampleActor(parent, frame, &parentPosition, &pathId, &parentDirection, &value, 0) != 0) {
			origin = &parentPosition;
		} else {
			origin = &record->scenePosition[index];
		}
	} else {
		origin = &record->scenePosition[index];
	}
	SetTranslateTransformedCoord(&origin->x);
	memset(&in, 0, sizeof(in));
	RotateY((int)(record->sceneAngle[index].y * (65536.0f / 360.0f)));
	SampleCameraAnim(&in, (CameraAnim *)this->data->sceneAnimations[index],
	             (float)record->sceneFrame[index] + ((float)frame - (float)record->sceneStart[index]) * record->sceneSpeed[index] * 0.5f,
	             &result);
	PopMatrix();
	if ((this->sceneFlags & 2) != 0) {
		out->x = result.position.x;
		out->y = result.position.y;
		out->z = result.position.z;
	} else if (this->SampleActor(entity, frame, out, &pathId, &parentDirection, &value, 0) == 0) {
		*out = record->scenePosition[index];
	}
	this->sceneTarget.x = result.direction.x;
	this->sceneTarget.y = result.direction.y;
	this->sceneTarget.z = result.direction.z;
	this->sceneRoll = result.roll;
	this->sceneFov = result.fov;
}

// Address: 0x0001EFC0
// Status: matching
// Quality: stand-in (volatile, see note)
// The weights have the original slots (after 0x3c, before 0x34). The original loads a weight first in the three
// products of the direction, where VC7 loads a local array first whatever the source order, so these reads go through a
// volatile cast. That is a stand-in that gives the bytes, not a claim about the original wording. The parentheses are
// load-bearing: `((after * point[0].y) + ...)` for y and `(... + (step[0].z * after))` for z give the original term order.
// Written out `/ (second - first)` keeps the six divisions (a span local becomes one reciprocal); the step pair is one
// array (original slots); the count - 2 case computes its difference directly (the original keeps the x difference on the
// FPU for both paths).
// Samples a path segment of an actor at a frame: the position between the
// two points around it (the curve of the path may bend the parameter), the
// direction it moves in (blended between the directions at the two points)
// and the value of the point before it.
void CEventPlayer::SamplePath(int entity, int segment, int frame, D3DVECTOR * position, D3DVECTOR * direction, DWORD * value) {
	EventEntityRecord * record = this->entities[entity]->record;

	int start = record->pathStart[segment];
	int end = record->pathEnd[segment];
	UINT path = record->pathIds[segment];
	EventData * data = this->data;
	int length = end - start;
	UINT count = data->pathPointCount[path];
	D3DVECTOR * points = data->pathPoints[path];
	DWORD * values = data->pathValues[path];
	if (count == 1 || frame < start || length <= 0) {
		*position = points[0];
		direction->x = 0.0f;
		direction->y = 0.0f;
		direction->z = -1.0f;
		*value = values[0];
		return;
	}
	if (frame > end) {
		*position = points[count - 1];
		direction->x = position->x - points[count - 2].x;
		direction->y = position->y - points[count - 2].y;
		direction->z = position->z - points[count - 2].z;
		*value = values[count - 1];
		return;
	}
	float t = (float)(UINT)(frame - start) / (float)length;
	if (data->pathEased[path] != 0) {
		t = this->MapThroughCurve(path, t);
	}
	UINT index = (int)(t * (float)(count - 1));
	float first = (float)index * (float)length / (float)(count - 1);
	float second = (float)length * (float)(index + 1) / (float)(count - 1);
	float position_ = (float)length * t;
	if (position_ == (float)length) {
		*position = points[index];
		*value = values[index];
		return;
	}
	D3DVECTOR * point = &points[index];
	float after = second - position_;
	float before = position_ - first;
	position->x = (after * point[0].x + before * point[1].x) / (second - first);
	position->y = ((after * point[0].y) + before * point[1].y) / (second - first);

	position->z = (before * point[1].z + after * point[0].z) / (second - first);
	*value = values[index];
	if (index == count - 1) {
		direction->x = point[0].x - point[-1].x;
		direction->y = point[0].y - point[-1].y;
		direction->z = point[0].z - point[-1].z;
		return;
	}
	if (index == count - 2) {
		direction->x = point[1].x - point[0].x;
		direction->y = point[1].y - point[0].y;
		direction->z = point[1].z - point[0].z;
		return;
	}
	D3DVECTOR step[2];   // the steps into and out of the point
	step[0].x = point[1].x - point[0].x;
	step[0].y = point[1].y - point[0].y;
	step[0].z = point[1].z - point[0].z;
	vNormalized(&step[0], &step[0]);
	step[1].x = points[index + 2].x - point[1].x;
	step[1].y = point[2].y - point[1].y;
	step[1].z = point[2].z - point[1].z;
	vNormalized(&step[1], &step[1]);
	direction->x = (*(volatile float *)&before * step[1].x + *(volatile float *)&after * step[0].x) / (second - first);
	direction->y = ((*(volatile float *)&after * step[0].y) + *(volatile float *)&before * step[1].y) / (second - first);
	direction->z = (*(volatile float *)&before * step[1].z + (*(volatile float *)&after * step[0].z)) / (second - first);
}

// Address: 0x0001F340
// Status: matching
// Samples an actor at a frame: the position, the direction it moves in and
// a value of the path. Returns which kind of segment gave it (see
// FindSegment), 0 when none covers the frame.
int CEventPlayer::SampleActor(int entity, UINT frame, D3DVECTOR * position, int * pathId, D3DVECTOR * direction, DWORD * value, int useScene) {
	EventEntityRecord * record = this->entities[entity]->record;
	UINT kind;
	int index = this->FindSegment(entity, frame, useScene, &kind);
	if (index < 0) {
		return 0;
	}
	switch (kind) {
	case 1: {
		int unused;
		this->SampleActor(record->followActor[index], frame, position, &unused, direction, value, 0);
		position->x += record->followOffset[index].x;
		position->y += record->followOffset[index].y;
		position->z += record->followOffset[index].z;
		return 1;
	}
	case 2:
		this->SampleScene(entity, index, frame, position);
		return 2;
	default:
		this->SamplePath(entity, index, frame, position, direction, value);
		*pathId = record->pathIds[index];
		return 1;
	}
}

// Address: 0x0001F450
// Status: matching
// Finds the frame of each resource animation an actor plays at an event
// frame (at most two): the index of the resource in the event data's list and
// the frame of its animation, doubled speed, looping or held on the last frame.
// With two resources playing together it also sets the weight of the second
// (the actor's blend) from how their segments overlap. Returns 0 when the
// actor plays none.
// Between 60 Hz frames the animations are s_part of an event frame further on (StepActors asks for the frame shown).
int CEventPlayer::ResourceFrames(int entity, int frame, int * indices, float * frames) {
	EventEntityRecord * record = this->entities[entity]->record;
	void ** table = this->data->resources;
	if (record->resourceCount == 0 || table == NULL) {
		indices[1] = -1;
		indices[0] = -1;
		*frames = 0.0f;
		return 0;
	}
	int found = this->FindResources(entity, frame, indices);
	if (found <= 0) {
		return 0;
	}
	for (int i = 0; i < found; i++) {
		int index = indices[i];
		if (index >= 0) {
			float speed = record->resourceSpeed[index];
			if (speed <= 0.0f) {
				speed = 0.0001f;
			}
			Motion * animation = (Motion *)table[record->resources[index]];
			if (animation == NULL) {
				return 0;
			}
			int ticks = record->resourceLength[index] - record->resourceStart[index] + frame;
			if (record->resourceLoop[index] != 0) {
				if (record->resourceStart[index] == record->resourceEnd[index]) {
					frames[i] = (float)record->resourceLength[index];
				} else {
					int period = (int)((float)(animation->frames * 2) / speed);
					frames[i] = ((float)(ticks % period) + s_part) * speed * 0.5f;
				}
			} else {
				float f = speed * ((float)ticks + s_part) * 0.5f;
				float last = (float)animation->frames;
				if (!(f < last)) {
					f = last - 1.0f;
				}
				frames[i] = f;
			}
			int count = ((Motion *)table[record->resources[index]])->frames;
			if ((float)count <= frames[i]) {
				frames[i] = (float)(count - 1);
			}
		}
	}
	if (found >= 2) {
		UINT startB = record->resourceStart[indices[1]];
		UINT startA = record->resourceStart[indices[0]];
		int mode;
		if (startB == startA) {
			mode = 2;
		} else if (startB < startA) {
			mode = (record->resourceEnd[indices[1]] < record->resourceEnd[indices[0]]) ? 1 : 2;
		} else {
			mode = (record->resourceEnd[indices[0]] < record->resourceEnd[indices[1]]) ? 0 : 2;
		}
		switch (mode) {
		case 0:
			this->entities[entity]->blend = ((float)frame + s_part - (float)startB) / ((float)record->resourceEnd[indices[0]] - (float)startB);
			break;
		case 1:
			this->entities[entity]->blend = 1.0f - ((float)frame + s_part - (float)startA) / ((float)record->resourceEnd[indices[1]] - (float)startA);
			break;
		default:
			this->entities[entity]->blend = 0.5f;
			break;
		}
	}
	if (indices[0] >= 0) {
		indices[0] = record->resources[indices[0]];
	}
	if (indices[1] >= 0) {
		indices[1] = record->resources[indices[1]];
	}
	return 1;
}

// Address: 0x0001F750
// Status: matching
// The angle (0x10000 a turn) of an actor's heading in the floor plane, from
// the direction (0, 0, -1).
int CEventPlayer::ActorHeading(int entity) {
	D3DVECTOR forward = { 0.0f, 0.0f, -1.0f };
	D3DVECTOR heading = this->entities[entity]->direction;
	heading.y = 0.0f;
	float length = FSqrt(heading.x * heading.x + heading.z * heading.z);
	heading.x = heading.x * (1.0f / length);
	heading.z = (1.0f / length) * heading.z;
	float cosine = vDot(&heading, &forward);
	int angle = ASin(cosine);
	if (heading.x > 0.0f) {
		return 0x10000 - angle;
	}
	return angle;
}

// Address: 0x0001F820
// Status: matching
// Loads the file of a kind of actor: from the event file (type 9, index 2)
// or, for the kinds the event file marks, from the first enemy file.
// The marks and the indexes are read as EventInfo's members: EventFile's offsets (0x50 and 0x58) are the Xbox's, and
// with pointers of 8 bytes the members are elsewhere, so a kind taken from the enemy file (the police running in the
// scenes of 1,96 and 8,13) was read as one of the event's own, got no animation and crashed NewAnimation.
void CEventPlayer::LoadActorFile(UINT kind) {
	EventInfo * file = (EventInfo *)FileGet(eFILETYPE_EVENT, this->data->eventId, 0, 0);
	switch (file->resourceFetched_MAYBE[kind]) {
	case 1: {
		EventEnemyFile * enemy = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0, 0, 0);
		if (enemy != NULL) {
			this->data->resources[kind] = enemy->list[file->resourceUnusedB_MAYBE[kind]];
		}
		break;
	}
	default:
		this->data->resources[kind] = FileGet(eFILETYPE_EVENT, this->data->eventId, 2, kind);
		break;
	}
}

// Address: 0x0001F8B0
// Status: matching
// The switch reads this->data->updateFlags (the cases read data->...): with
// the same expression VC7 keeps the value in ebx and folds the table index of
// the single-kind cases to constants; the original reloads it in each case.
// Case 0xC is last (its moverFlags = 0 is the shared tail of the failed
// loads); id is read before slot; the file tests are written positive first,
// the second as an else-if (a nested `== NULL` test with break rotates the
// scratch registers of that arm, so the two FileGet(type, id, 1, 0) tails do
// not cross-jump). The final loop reads the source entry through a pointer
// taken before it (the original's hoisted shl/add and its 1.0f/~0x10
// registers).
// Loads the parts of a kind of actor by its update kind (updateFlags): the
// player's own parts (2), parts listed in g_partSources (most kinds), a person
// of the crowd (0xC), or the first or second entry of a file (0x13, 0x15).
// A kind whose file is missing is switched off. Then every part is set to
// full scale and its draw flag cleared (set again for the parts other than
// the one named by the table when the kind has a second set of parts).
void CEventPlayer::LoadActorParts(UINT kind) {
	EventData * data = this->data;
	if (data->moverFlags[kind] == 0) {
		return;
	}
	EventPartFile * file;
	switch (this->data->updateFlags[kind]) {
	case 0:
		data->moverFlags[kind] = 0;
		break;
	case 2: {
		data->partCount[kind] = 0xD;
		UINT id = data->characterIds[kind];
		int slot = data->playerSlot[kind];
		if (slot >= 0) {
			id = g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE));
		}
		if (FileGet(eFILETYPE_CURRENT_PLAYER, id, 0, 0) != NULL) {
			for (int j = 0; j < data->partCount[kind]; j++) {
				data->parts[kind]->object[j] = (EventResourceObject *)FileGet(eFILETYPE_CURRENT_PLAYER, id, 0, j);
			}
			if (data->hasExtraPart[kind] == 0) {
				break;
			}
			data->extraParts[kind] = (EventResourceObject *)FileGet(eFILETYPE_CURRENT_PLAYER, id, 1, 0);
		} else if (FileGet(eFILETYPE_PLAYER, id, 0, 0) != NULL) {
			for (int j = 0; j < data->partCount[kind]; j++) {
				data->parts[kind]->object[j] = (EventResourceObject *)FileGet(eFILETYPE_PLAYER, id, 0, j);
			}
			if (data->hasExtraPart[kind] == 0) {
				break;
			}
			data->extraParts[kind] = (EventResourceObject *)FileGet(eFILETYPE_PLAYER, id, 1, 0);
		} else {
			data->moverFlags[kind] = 0;
		}
		break;
	}
	case 3: case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11:
	case 13: case 14: case 15: case 16: case 17: case 0x14: case 0x16: case 0x17: case 0x18: {
		EventPartSource * source = &g_partSources[data->updateFlags[kind]];
		data->partCount[kind] = source->count;
		file = (EventPartFile *)FileGet(source->type, source->id, 0, 0);
		if (file != NULL) {
			for (int j = 0; j < source->count; j++) {
				data->parts[kind]->object[j] = file->list[j];
			}
			if (data->hasExtraPart[kind] != 0 && source->shownPart >= 0) {
				data->extraParts[kind] = file->list[source->shownPart];
			}
		} else {
			data->moverFlags[kind] = 0;
		}
		break;
	}
	case 0x12: {
		EventPartSource * source = &g_partSources[data->updateFlags[kind]];
		data->partCount[kind] = source->count;
		file = (EventPartFile *)FileGet(source->type, source->id, 0, 0);
		if (file != NULL) {
			for (int j = 0; j < source->count; j++) {
				data->parts[kind]->object[j] = file->list[j];
			}
			if (data->hasExtraPart[kind] != 0 && source->shownPart >= 0) {
				data->extraParts[kind] = file->list[source->shownPart];
			}
			data->parts[kind]->object[0] = file->list[6];
		} else {
			data->moverFlags[kind] = 0;
		}
		break;
	}
	case 0x13: {
		EventPartSource * source = &g_partSources[data->updateFlags[kind]];
		file = (EventPartFile *)FileGet(source->type, source->id, 0, 0);
		if (file != NULL) {
			data->partCount[kind] = 1;
			data->parts[kind]->object[0] = file->list[4];
			break;
		}
		data->moverFlags[kind] = 0;
		break;
	}
	case 0x15: {
		EventPartSource * source = &g_partSources[data->updateFlags[kind]];
		file = (EventPartFile *)FileGet(source->type, source->id, 0, 0);
		if (file != NULL) {
			data->partCount[kind] = 1;
			data->parts[kind]->object[0] = file->list[1];
			break;
		}
		data->moverFlags[kind] = 0;
		break;
	}
	case 0xC:
		file = (EventPartFile *)FileGet(eFILETYPE_PEOPLE, 0, 0, 0);
		if (file != NULL) {
			data->partCount[kind] = 1;
			data->parts[kind]->object[0] = file->list[kind % file->count];
			break;
		}
		data->moverFlags[kind] = 0;
		break;
	}
	EventPartSource * source = &g_partSources[data->updateFlags[kind]];
	for (int j = 0; j < data->partCount[kind]; j++) {
		if (data->moverFlags[kind] != 0 && data->parts[kind]->object[j] != NULL) {
			data->parts[kind]->object[j]->alphaOverride = 1.0f;
			data->parts[kind]->object[j]->secondAlpha = 1.0f;
			if (data->hidesOtherParts[kind] != 0) {
				if (j != source->shownPart) {
					data->parts[kind]->object[j]->flags &= ~0x10;
					data->parts[kind]->object[j]->flags |= 0x10;
				}
			} else {
				data->parts[kind]->object[j]->flags &= ~0x10;
			}
		}
	}
}

// Address: 0x0001FD10
// Status: matching
// Both locals are loaded before the test because each has two uses; the kind
// read twice gives the shared kind * 4 (shl).
// Gives a kind of actor (from the third on) the fixed texture key of SetDrawStates.
void CEventPlayer::UseFixedTextureKey(UINT entity) {
	EventEntity * actor = this->entities[entity];
	EventData * data = this->data;
	if (entity > 1 && data->moverFlags[actor->record->kind] != 0) {
		data->textureKeyKind[actor->record->kind] = 2;
	}
}

// Address: 0x0001FD50
// Status: matching
// Makes the two owned parts of an actor (0x118 bytes each) from the 13th and
// 14th part of its kind and sets them up.
void CEventPlayer::MakeOwnedParts(UINT entity) {
	EventEntity * actor = this->entities[entity];
	EventData * data = this->data;
	actor->firstGrid = new CClothGrid_MAYBE(data->parts[actor->record->kind]->object[12]);
	actor->firstGrid->MakeGrid();
	actor->firstGrid->gravity = 0.0f;
	actor->firstGrid->velocityScale = 0.6f;
	actor->firstGrid->anchorPull = 0.08f;
	actor->firstGrid->windStrength = 0.0f;
	actor->firstGrid->wobbleStrength = 0.0f;
	actor->secondGrid = new CClothGrid_MAYBE(data->parts[actor->record->kind]->object[13]);
	actor->secondGrid->MakeGrid();
	actor->secondGrid->gravity = 0.0f;
	actor->secondGrid->velocityScale = 0.6f;
	actor->secondGrid->anchorPull = 0.04f;
	actor->secondGrid->windStrength = 0.0f;
	actor->secondGrid->wobbleStrength = 0.0f;
}

// Address: 0x0001FE80
// Status: matching
// A countdown of an actor: restarted at 5 on one frame in 120 (random),
// counted down to 0 otherwise.
void CEventPlayer::RandomCountdown(UINT entity) {
	if (!g_frame) {
		return;
	}
	if ((int)(g_fRng.get() * 120.0f) == 0) {
		this->entities[entity]->blinkFrames = 5;
	}
	if (this->entities[entity]->blinkFrames > 0) {
		this->entities[entity]->blinkFrames--;
	}
}

// Address: 0x0001FED0
// Status: matching
// Steps the animation of a kind of actor (from the third on): the 20th
// entry of the first enemy file 12, advanced by half a frame.
void CEventPlayer::AdvanceActorAnimation(UINT entity) {
	EventEntity * actor = this->entities[entity];
	if (entity > 1 && this->data->moverFlags[actor->record->kind] != 0) {
		EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0xC, 0, 0);
		if (file != NULL) {
			addModOrClamp((Motion *)file->list[19], &actor->effectFrame, 0.5f * g_step, 0);
		}
	}
}

// Address: 0x0001FF30
// Status: matching
// As AdvanceActorAnimation, with the second entry of file 0x11.
void CEventPlayer::AdvanceFile11Animation(UINT entity) {
	EventEntity * actor = this->entities[entity];
	if (entity > 1 && this->data->moverFlags[actor->record->kind] != 0) {
		EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0x11, 0, 0);
		if (file != NULL) {
			addModOrClamp((Motion *)file->list[1], &actor->effectFrame, 0.5f * g_step, 0);
		}
	}
}

// Address: 0x0001FF90
// Status: matching
// As AdvanceActorAnimation, with the third entry of file 0x10.
void CEventPlayer::AdvanceFile10Animation(UINT entity) {
	EventEntity * actor = this->entities[entity];
	if (entity > 1 && this->data->moverFlags[actor->record->kind] != 0) {
		EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0x10, 0, 0);
		if (file != NULL) {
			addModOrClamp((Motion *)file->list[2], &actor->effectFrame, 0.5f * g_step, 0);
		}
	}
}

// Address: 0x0001FFF0
// Status: matching
// Draws the two owned parts of an actor (made by MakeOwnedParts) in the pose
// of its resource, one at each of two points of the stage, and advances
// the four animations of file 0x14 into file14Frames.
void CEventPlayer::DrawOwnedParts(UINT entity) {
	EventEntity * actor = this->entities[entity];
	EventData * data = this->data;
	EventEnemyFile * file = NULL;
	file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0x14, 0, 0);
	if (data->moverFlags[actor->record->kind] != 0) {
		Progress * progress = data->parts[actor->record->kind]->object[2];
		// the two cloths step a whole frame on the 60 Hz frames (a step of theirs is a frame's, whatever g_step says here)
		if (actor->resource != -1 && g_frame) {
			float step = g_step;
			g_step = 1.0f;
			D3DVECTOR4 point;
			PushMatrix();
			SetTranslateTransformedCoord(&actor->position.x);
			RotateY(actor->heading + actor->turn);
			if (this->data->pathTilts[actor->pathId] != 0) {
				RotateX(actor->pitch);
			}
			RotateZ(actor->roll);
			progress->Animate((Motion *)data->resources[actor->resource], actor->resourceFrame);
			progress->LoadMeshMatrix(10);
			actor->firstGrid->StepNodes();
			progress->LoadMeshMatrix(1);
			TransformVertex(&point.x, g_sphereOffsetMesh1_MAYBE);
			point.w = 3.1603f;
			actor->secondGrid->AddVector(&point);
			progress->LoadMeshMatrix(2);
			TransformVertex(&point.x, g_sphereOffsetMesh2_MAYBE);
			point.w = 3.4805f;
			actor->secondGrid->AddVector(&point);
			progress->LoadMeshMatrix(9);
			actor->secondGrid->StepNodes();
			PopMatrix();
			g_step = step;
		}
		if (file != NULL) {
			for (UINT i = 0; i < 4; i++) {
				addModOrClamp((Motion *)file->list[i], &this->file14Frames[i], 0.5f * g_step, 0);
			}
		}
	}
}

// Address: 0x00020160
// Status: matching
// As AdvanceActorAnimation, with the fifth entry of file 2.
void CEventPlayer::AdvanceFile2Animation(UINT entity) {
	EventEntity * actor = this->entities[entity];
	if (entity > 1 && this->data->moverFlags[actor->record->kind] != 0) {
		EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 2, 0, 0);
		if (file != NULL) {
			addModOrClamp((Motion *)file->list[4], &actor->effectFrame, 0.5f * g_step, 0);
		}
	}
}

// Address: 0x000201C0
// Status: matching
// Draws the first object of enemy file 0x12 turned to the direction of the
// player source (the heading from its x and z), with additive blending
// while it clears its animation.
void CEventPlayer::DrawFacingObject() {
	EventPartFile * file = (EventPartFile *)FileGet(eFILETYPE_ENEMY, 0x12, 0, 0);
	LightSettings * source = g_lightStack.ptrIntoArray1;
	if (file == NULL) {
		return;
	}
	EventResourceObject * object = file->list[0];
	if (object == NULL) {
		return;
	}
	int angle;
	if (source->rotationDirection.z != 0.0f) {
		angle = ATan(source->rotationDirection.x, source->rotationDirection.z) + 0x8000;
	} else if (source->rotationDirection.x > 0.0f) {
		angle = -0x4000;
	} else if (source->rotationDirection.x < 0.0f) {
		angle = 0x4000;
	} else {
		angle = 0;
	}
	PushMatrix();
	RotateY(angle);
	g_pMGameGLInterface->SetBlendFunc(0x306, 0);
	object->Draw(0, 0);
	g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
	PopMatrix();
}

// Address: 0x000202A0
// Status: matching
// When the actor is in the given state, sets the animation of the first
// part of its kind (the actor's own value goes with it when one is given)
// and attaches three more parts of the kind to it.
void CEventPlayer::DrawPlayerParts(int entity, int state, Motion * animation, float unused) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		UINT kind = actor->record->kind;
		EventResourceObject * object = data->parts[kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, actor->resourceFrame);
		} else {
			object->Draw(0, 0);
		}
		data->parts[kind]->object[1]->DrawAt(object);
		data->parts[kind]->object[5]->DrawAt(object);
		data->parts[kind]->object[9]->DrawAt(object);
	}
}

// Address: 0x00020330
// Status: matching
// As DrawPlayerParts for the first part only, then DrawFacingObject.
void CEventPlayer::DrawWithFacingObject(int entity, int state, Motion * animation, float unused) {
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		EventResourceObject * object = this->data->parts[actor->record->kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, actor->resourceFrame);
		} else {
			object->Draw(0, 0);
		}
		this->DrawFacingObject();
	}
}

// Address: 0x000203A0
// Status: matching
// As DrawWithFacingObject, with the part marked not drawn and at full scale.
void CEventPlayer::DrawMover10(int entity, int state, Motion * animation, float unused) {
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		EventResourceObject * object = this->data->parts[actor->record->kind]->object[0];
		object->flags |= 0x10;
		object->alphaOverride = 1.0f;
		if (animation != 0) {
			object->Draw(animation, actor->resourceFrame);
		} else {
			object->Draw(0, 0);
		}
		this->DrawFacingObject();
	}
}

// Address: 0x00020420
// Status: matching
// When the actor is in the given state: starts the animation on its first
// part (the actor's own value goes with it when one is given), attaches the
// part of the set its first look value picks (negative values count as 0)
// and draws DrawFacingObject.
void CEventPlayer::DrawMover5(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		UINT kind = actor->record->kind;
		int look[3];
		for (int i = 0; i <= 2; i++) {
			look[i] = actor->look.value[i];
			if (look[i] < 0) {
				look[i] = 0;
			}
		}
		EventResourceObject * object = data->parts[kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, actor->resourceFrame);
		} else {
			object->Draw(0, 0);
		}
		data->parts[kind]->object[look[0] + 6]->DrawAt(object);
		this->DrawFacingObject();
	}
}

// Address: 0x000204D0
// Status: matching
// As DrawMover5 with the part of the first set (object 1 on) attached
// and no drawing.
void CEventPlayer::DrawMover6(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		UINT kind = actor->record->kind;
		int look[3];
		for (int i = 0; i <= 2; i++) {
			look[i] = actor->look.value[i];
			if (look[i] < 0) {
				look[i] = 0;
			}
		}
		EventResourceObject * object = data->parts[kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, actor->resourceFrame);
		} else {
			object->Draw(0, 0);
		}
		data->parts[kind]->object[look[0] + 1]->DrawAt(object);
	}
}

// Address: 0x00020570
// Status: matching
// As DrawMover6 but with the given value, and a part of each of the three
// sets of the kind attached (the first set takes object 3 or 4 when its
// look value is 3, by the countdown of the actor).
void CEventPlayer::DrawMover3(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		UINT kind = actor->record->kind;
		EventResourceObject * object = data->parts[kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		int look[3];
		int i = 0;  // the counter outside the for clause is needed for code generation
		for (; i <= 2; i++) {
			look[i] = actor->look.value[i];
			if (look[i] < 0) {
				look[i] = 0;
			}
		}
		if (look[0] == 3) {
			// The index in a local fixes the order of the part load and the index arithmetic.
			int partIndex = (actor->blinkFrames <= 0) + 3;
			data->parts[kind]->object[partIndex]->DrawAt(object);
		} else {
			data->parts[kind]->object[look[0] + 1]->DrawAt(object);
		}
		data->parts[kind]->object[look[1] + 5]->DrawAt(object);
		data->parts[kind]->object[look[2] + 9]->DrawAt(object);
		this->DrawFacingObject();
	}
}

// Address: 0x00020670
// Status: matching
// Clears the animation of the first part in state 8 (or starts the given
// one), and of the extra part of the kind in states 15 and 16.
void CEventPlayer::DrawMover13(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	UINT kind = this->entities[entity]->record->kind;
	EventResourceObject * object = data->parts[kind]->object[0];
	switch ((UINT)state) {
	case 8:
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		break;
	case 15:
	case 16:
		if (data->hasExtraPart[kind] != 0) {
			EventResourceObject * extra = data->extraParts[kind];
			if (extra != NULL) {
				extra->Draw(0, 0);
			}
		}
		break;
	}
}

// Address: 0x00020700
// Status: matching
// When the actor is in the given state: the animation of the second part.
void CEventPlayer::SetSecondPartAnimation(int entity, int state, Motion * animation, float frame) {
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		EventResourceObject * object = this->data->parts[actor->record->kind]->object[1];
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
	}
}

// Address: 0x00020760
// Status: matching
// Sets up the first part by state (8, 13, 15 and 16; needs enemy file 12):
// state 8 starts the animation and weights the four values 2 or 0 by the
// kind; state 13 draws the first part again with additive blending and
// animates the fifth object; states 15 and 16 attach the extra part.
void CEventPlayer::DrawMover14(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0xC, 0, 0);
	if (file == NULL) {
		return;
	}
	UINT kind = actor->record->kind;
	EventResourceObject * object = data->parts[kind]->object[0];
	switch (state) {
	case 8:
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		object->SetShaderConstants();
		for (int i = 0; i < 4; i++) {
			if (data->shaderMode_MAYBE[kind] != 0) {
				object->shaderValues[i] = 2.0f;
			} else {
				object->shaderValues[i] = 0.0f;
			}
		}
		break;
	case 13:
		object->SetShaderConstants();
		g_pMGameGLInterface->SetBlendFunc(0x302, 1);
		data->parts[kind]->object[2]->DrawAt(object);
		g_pMGameGLInterface->SetCullMode(0);
		object->Animate(animation, frame);
		LoadMatrix(object->matrices->m);
		data->parts[kind]->object[4]->Draw((Motion *)file->list[19], actor->effectFrame);
		g_pMGameGLInterface->SetCullMode(1);
		g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		break;
	case 15:
	case 16:
		if (data->hasExtraPart[kind] != 0) {
			EventResourceObject * extra = data->extraParts[kind];
			if (extra != NULL) {
				extra->DrawAt(object);
			}
		}
		break;
	}
}

// Address: 0x00020900
// Status: matching
// When the actor is in the given state: the four values of the first part
// set to 2, its animation started, additive blending and the part drawn
// through itself.
void CEventPlayer::DrawMover18(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		UINT kind = actor->record->kind;
		EventResourceObject * object = data->parts[kind]->object[0];
		for (int i = 0; i < 4; i++) {
			if (data->shaderMode_MAYBE[kind] != 0) {
				object->shaderValues[i] = 2.0f;
			} else {
				object->shaderValues[i] = 2.0f;
			}
		}
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		object->SetShaderConstants();
		data->parts[kind]->object[0]->DrawAt(object);
	}
}

// Address: 0x000209B0
// Status: matching
// When the actor is in the given state: the animation of the first part.
void CEventPlayer::SetFirstPartAnimation(int entity, int state, Motion * animation, float frame) {
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		EventResourceObject * object = this->data->parts[actor->record->kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
	}
}

// Address: 0x00020A10
// Status: matching
// When the actor is in the given state: the four values of the first part
// set to 2 and its animation started.
void CEventPlayer::DrawMover19(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		UINT kind = actor->record->kind;
		EventResourceObject * object = data->parts[kind]->object[0];
		for (int i = 0; i < 4; i++) {
			if (data->shaderMode_MAYBE[kind] != 0) {
				object->shaderValues[i] = 2.0f;
			} else {
				object->shaderValues[i] = 2.0f;
			}
		}
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
	}
}

// Address: 0x00020A90
// Status: matching
// The shader value is set in a loop of one, the four-value loop of DrawMover18
// cut down: its counter is the one the animation loop reuses, which keeps the
// store ahead of the vtable load of SetAnimation and gives the [eax + esi]
// order of the list[i] load.
// With enemy file 0x14 (none is needed to do anything in state 8): state 8
// sets up the third part with three more attached, draws the owned parts of
// the actor and animates the four objects of the file from file14Frames; states
// 15 and 16 clear the extra part.
void CEventPlayer::DrawMover20(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0x14, 0, 0);
	UINT kind = actor->record->kind;
	switch ((UINT)state) {
	case 8: {
		EventResourceObject * object = data->parts[kind]->object[2];
		for (int i = 0; i < 1; i++) {
			object->shaderValues[i] = 2.0f;
		}
		object->shaderFlags_MAYBE = 0x102;
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		data->parts[kind]->object[5]->DrawAt(object);
		data->parts[kind]->object[8]->DrawAt(object);
		data->parts[kind]->object[9]->DrawAt(object);
		PopMatrix();
		actor->firstGrid->DrawModel();
		actor->secondGrid->DrawModel();
		PushMatrix();
		if (file != NULL) {
			PushMatrix();
			LoadMatrix(this->matrix);
			SetTranslateTransformedCoord(g_file14Position_MAYBE);
			for (int i = 0; i < 4; i++) {
				file->objects[i]->Draw((Motion *)file->list[i], this->file14Frames[i]);
			}
			PopMatrix();
		}
		break;
	}
	case 15:
	case 16:
		if (data->hasExtraPart[kind] != 0) {
			EventResourceObject * extra = data->extraParts[kind];
			if (extra != NULL) {
				extra->Draw(0, 0);
			}
		}
		break;
	}
}

// Address: 0x00020C00
// Status: matching
// As DrawMover20 but starting from file 0x14 (a missing file ends it) and
// with the owned parts drawn through additive blending.
void CEventPlayer::DrawMover24(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0x14, 0, 0);
	if (file == NULL) {
		return;
	}
	UINT kind = actor->record->kind;
	switch ((UINT)state) {
	case 8: {
		EventResourceObject * object = data->parts[kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		data->parts[kind]->object[5]->DrawAt(object);
		data->parts[kind]->object[8]->DrawAt(object);
		data->parts[kind]->object[9]->DrawAt(object);
		PopMatrix();
		actor->firstGrid->DrawModel();
		actor->secondGrid->DrawModel();
		PushMatrix();
		g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		PushMatrix();
		LoadMatrix(this->matrix);
		SetTranslateTransformedCoord(g_file14Position_MAYBE);
		for (int i = 0; i < 4; i++) {
			file->objects[i]->Draw((Motion *)file->list[i], this->file14Frames[i]);
		}
		PopMatrix();
		break;
	}
	case 15:
	case 16:
		if (data->hasExtraPart[kind] != 0) {
			EventResourceObject * extra = data->extraParts[kind];
			if (extra != NULL) {
				extra->Draw(0, 0);
			}
		}
		break;
	}
}

// Address: 0x00020D70
// Status: matching
// Clears the draw flag of the first part and sets it up by state: 8 starts
// the animation; 13 draws it again with the blend of enemy file 2; 15 and 16
// move the second part up and show it.
void CEventPlayer::DrawMover23(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	UINT kind = actor->record->kind;
	EventResourceObject * object = data->parts[kind]->object[0];
	object->flags &= ~0x10;
	switch (state) {
	case 8:
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		break;
	case 13: {
		EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 2, 0, 0);
		if (file != NULL) {
			EventResourceObject * effect = file->objects[2];
			g_pMGameGLInterface->SetCullMode(0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 1);
			object->Animate(animation, frame);
			LoadMatrix(object->matrices->m);
			effect->Draw((Motion *)file->list[4], actor->effectFrame);
			g_pMGameGLInterface->SetCullMode(1);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
		break;
	}
	case 15:
	case 16: {
		float offset[3] = { 0.0f, 6.0f, 0.0f };
		SetTranslateTransformedCoord(offset);
		data->parts[kind]->object[1]->flags &= ~0x10;
		EventResourceObject * second = data->parts[kind]->object[1];
		if (data->hasExtraPart[kind] != 0) {
			second->Draw(0, 0);
		}
		break;
	}
	}
}

// Address: 0x00020F10
// Status: matching
// When the actor is in the given state: the animation of the first part;
// in state 13 also the blend of enemy file 0x11 (its fourth object).
void CEventPlayer::DrawMover25(int entity, int state, Motion * animation, float frame) {
	EventEntity * actor = this->entities[entity];
	EventData * data = this->data;
	EventResourceObject * object = data->parts[actor->record->kind]->object[0];
	if (actor->drawPhase == state) {
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
	}
	if (state == 13) {
		EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0x11, 0, 0);
		if (file != NULL) {
			EventResourceObject * effect = file->objects[3];
			g_pMGameGLInterface->SetCullMode(0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 1);
			object->Animate(animation, frame);
			LoadMatrix(object->matrices->m);
			effect->Draw((Motion *)file->list[1], actor->effectFrame);
			g_pMGameGLInterface->SetCullMode(1);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
	}
}

// Address: 0x00021010
// Status: matching
// As DrawMover25 with enemy file 0x10 (its fifth object, animation 3).
void CEventPlayer::DrawMover26(int entity, int state, Motion * animation, float frame) {
	EventEntity * actor = this->entities[entity];
	EventData * data = this->data;
	EventResourceObject * object = data->parts[actor->record->kind]->object[0];
	if (actor->drawPhase == state) {
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
	}
	if (state == 13) {
		EventEnemyFile * file = (EventEnemyFile *)FileGet(eFILETYPE_ENEMY, 0x10, 0, 0);
		if (file != NULL) {
			EventResourceObject * effect = file->objects[4];
			g_pMGameGLInterface->SetCullMode(0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 1);
			object->Animate(animation, frame);
			LoadMatrix(object->matrices->m);
			effect->Draw((Motion *)file->list[2], actor->effectFrame);
			g_pMGameGLInterface->SetCullMode(1);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
	}
}

// Address: 0x00021110
// Status: matching
// As DrawWithFacingObject with the given value, then DrawFacingObject.
void CEventPlayer::DrawWithFacingObjectAtFrame(int entity, int state, Motion * animation, float frame) {
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		EventResourceObject * object = this->data->parts[actor->record->kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		this->DrawFacingObject();
	}
}

// Address: 0x00021180
// Status: matching
// When the actor is in the given state: the animation of the first part
// (the given value goes with it), the second part attached, DrawFacingObject.
void CEventPlayer::DrawMover9(int entity, int state, Motion * animation, float frame) {
	EventEntity * actor = this->entities[entity];
	EventData * data = this->data;
	if (actor->drawPhase == state) {
		UINT kind = actor->record->kind;
		EventResourceObject * object = data->parts[kind]->object[0];
		if (animation != 0) {
			object->Draw(animation, frame);
		} else {
			object->Draw(0, 0);
		}
		data->parts[kind]->object[1]->DrawAt(object);
		this->DrawFacingObject();
	}
}

// Address: 0x00021200
// Status: matching
// The second start/attach block is written in both arms of the weight test
// (VC7 merges the copies); written once after it, the second SetAnimation(0, 0)
// pushes both zeros before mov ecx, esi.
// When the actor is in the given state: starts the animation of the first
// part (with the actor value) and attaches the others to it, twice over;
// for the kinds that ask for it the parts get full weight in the first
// value. A kind of update 4 clears its extra part instead.
void CEventPlayer::SetKindAnimation(int entity, int state, Motion * animation, float frame) {
	EventData * data = this->data;
	EventEntity * actor = this->entities[entity];
	if (actor->drawPhase == state) {
		UINT kind = actor->record->kind;
		if (data->drawMode_MAYBE[kind] == 4) {
			EventResourceObject * extra = data->extraParts[kind];
			extra->Draw(0, 0);
			return;
		}
		for (int i = 0; i < data->partCount[kind]; i++) {
			EventResourceObject * part = data->parts[kind]->object[i];
			if (part != NULL) {
				if (i == 0) {
					if (animation != 0) {
						part->Draw(animation, actor->resourceFrame);
					} else {
						part->Draw(0, 0);
					}
				} else {
					part->DrawAt(data->parts[kind]->object[0]);
				}
				if (data->shaderMode_MAYBE[kind] != 0) {
					part->shaderValues[2] = 0.0f;
					part->shaderValues[0] = 1.0f;
					if (i == 0) {
						if (animation != 0) {
							part->Draw(animation, actor->resourceFrame);
						} else {
							part->Draw(0, 0);
						}
					} else {
						part->DrawAt(data->parts[kind]->object[0]);
					}
				} else {
					if (i == 0) {
						if (animation != 0) {
							part->Draw(animation, actor->resourceFrame);
						} else {
							part->Draw(0, 0);
						}
					} else {
						part->DrawAt(data->parts[kind]->object[0]);
					}
				}
			}
		}
	}
}

// Address: 0x00021320
// Status: matching
// Draws one actor in a phase: turns alpha blending on, picks the resource
// animation of the actor (when its record has resources) and runs the draw
// mover of the actor (g_drawMovers) for the kinds that are loaded. Phases 8
// and 13 draw with a blend of their own (source one for the kinds of update
// 3).
void CEventPlayer::DrawActor(int entity, int phase) {
	EventEntity * actor = this->entities[entity];
	EventData * data = this->data;
	Motion * animation = NULL;
	if (g_alphaBlendEnabled != 1) {
		g_alphaBlendEnabled = 1;
		g_pMGameGLInterface->setAlphaBlendEnabled(1);
	}
	if (this->entities[entity]->record->resourceCount != 0 && actor->resource != -1) {
		animation = (Motion *)data->resources[actor->resource];
	}
	UINT kind = actor->record->kind;
	if (data->moverFlags[kind] != 0) {
		if (phase == 8 || phase == 0xD) {
			if (data->drawMode_MAYBE[kind] == 3) {
				g_pMGameGLInterface->SetBlendFunc(0x302, 1);
			} else {
				g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
			}
		}
		(this->*g_drawMovers[actor->mover])(entity, phase, animation, actor->resourceFrame);
		if (phase == 8 || phase == 0xD) {
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
	}
}

// Address: 0x00021420
// Status: matching
// Draws an actor of the depth order in a phase, in its own matrix (the
// position and the three turns), unless its kind is of update 2 and its
// record asks for that to be skipped.
void CEventPlayer::DrawActorInOrder(int index, unsigned phase) {
	EventEntity * actor = this->entities[index];
	if (actor->record->hasPlayerModel == 0 || this->data->updateFlags[actor->record->kind] != 2) {
		PushMatrix();
		SetTranslateTransformedCoord(&actor->position.x);
		RotateY(actor->heading + actor->turn);
		if (this->data->pathTilts[actor->pathId] != 0) {
			RotateX(actor->pitch);
		}
		RotateZ(actor->roll);
		Scale(1.0f, 1.0f, 1.0f);
		this->DrawActor(index, phase);
		PopMatrix();
	}
}

// Address: 0x000214C0
// Status: matching
// The curve lookups are written as in StepActors (see there); the next
// key's value is the result when the two keys share a frame. The position of
// the second actor is passed by two calls in an if/else (VC7 shares their
// tail; a ternary argument does not).
// Places the camera of the event (CEventCamera) for this frame: it looks from
// the position of the first actor to the position of the second (a scene
// segment of the first actor may give both, with its own roll and field of
// view), rolled and zoomed by the two curves of the camera record. A curve
// holds the value of the key before the frame, or eases to the next key when
// the next key is marked so.
// The frame is s_at (PlaceCameraTick sets it).
void CEventPlayer::PlaceEventCamera() {
	D3DVECTOR none = { 0.0f, 0.0f, 0.0f };
	CEventCamera * camera = (CEventCamera *)g_lpActMan->GetAction(eACTID_EVENTCHILD1);
	camera->SetDrawChildren(1);
	int pathId;
	D3DVECTOR position;
	D3DVECTOR direction;
	DWORD value;
	int kind = this->SampleActor(0, s_at, &position, &pathId, &direction, &value, 1);
	camera->SetFrom(&position);
	if (kind == 2 && (this->sceneFlags & 4) != 0) {
		camera->SetAngle(this->sceneRoll);
	} else {
		EventEntityRecord * record = this->entities[0]->record;
		float frame = (float)s_at;
		int angle;
		if (record->angleCount <= 0) {
			angle = 0;
		} else {
			UINT k;
			for (k = 0; k < record->angleCount; k++) {
				if ((float)record->angleKeys[k] > frame) {
					break;
				}
			}
			float value[2];   // the values of the keys around the frame
			UINT beforeKey;
			if (k == 0) {
				value[0] = 0.0f;
				beforeKey = 0;
			} else {
				value[0] = (float)record->angleValues[k - 1];
				beforeKey = record->angleKeys[k - 1];
			}
			if (k >= record->angleCount) {
				angle = (int)(value[0] * (65536.0f / 360.0f));
			} else if (record->angleEased[k] == 0) {
				angle = (int)(value[0] * (65536.0f / 360.0f));
			} else {
				value[1] = (float)record->angleValues[k];
				UINT span = record->angleKeys[k] - beforeKey;
				angle = (int)(((float)span != 0.0f ? sub_scale_add(value[0], value[1], (frame - (float)beforeKey) / (float)span) : value[1]) * (65536.0f / 360.0f));
			}
		}
		camera->SetAngle(angle);
	}
	if (kind == 2 && (this->sceneFlags & 8) != 0) {
		camera->SetTo(&this->sceneTarget);
	} else {
		if (this->SampleActor(1, s_at, &position, &pathId, &direction, &value, 0) != 0) {
			camera->SetTo(&position);
		} else {
			camera->SetTo(&none);
		}
	}
	if (kind == 2 && (this->sceneFlags & 1) != 0) {
		camera->SetFov(this->sceneFov);
		return;
	}
	EventEntityRecord * record = this->entities[0]->record;
	float frame = (float)s_at;
	int fov;
	if (record->fovCount <= 0) {
		fov = 0x3555;   // 75 degrees
	} else {
		UINT k;
		for (k = 0; k < record->fovCount; k++) {
			if ((float)record->fovKeys[k] > frame) {
				break;
			}
		}
		float value[2];   // the values of the keys around the frame
		UINT beforeKey;
		if (k == 0) {
			value[0] = 75.0f;
			beforeKey = 0;
		} else {
			value[0] = (float)record->fovValues[k - 1];
			beforeKey = record->fovKeys[k - 1];
		}
		if (k >= record->fovCount) {
			fov = (int)(value[0] * (65536.0f / 360.0f));
		} else if (record->fovEased[k] == 0) {
			fov = (int)(value[0] * (65536.0f / 360.0f));
		} else {
			value[1] = (float)record->fovValues[k];
			UINT span = record->fovKeys[k] - beforeKey;
			fov = (int)(((float)span != 0.0f ? sub_scale_add(value[0], value[1], (frame - (float)beforeKey) / (float)span) : value[1]) * (65536.0f / 360.0f));
		}
	}
	camera->SetFov(fov);
}

// Address: 0x00021830
// Status: matching
// The two tests of the first exit are separate ifs: VC7 then emits that
// return 1 inline before it saves ebp (one combined test shares a single
// return 1 at the end). The text buffer (0x100, the frame) is declared at
// function scope, which keeps the load of the language table below the
// inline strcpy; the count of the next line is read through data, its wait
// through this->data, as the original loads them.
// Steps the subtitles; returns 1 when there are none left (or none in the
// language) and the caller can go on, 0 while a line is showing. A line is
// shown once the one before it has ended (GetWindowState gives the state of the
// text box: 0 free, 1 or 3 showing). States 1 and 3 count the frames of each
// page down and turn the page; state 3 (the last page of a line) also
// sets the wait before the next line. A new line is shown with its style,
// and for events that ask for it a second box (style 5) repeats it with the
// text of the language table between $n and $r$e$r.
int CEventPlayer::StepSubtitles() {
	char buffer[0x100];
	EventData * data = this->data;
	UINT lines = data->lineCounts[data->language];
	if (lines <= 0) {
		return 1;
	}
	if (this->line >= (int)lines) {
		return 1;
	}
	if (this->lineWait != 0) {
		this->lineWait--;
		return 0;
	}
	int line = this->line;
	if (line < 0) {
		line = 0;
	}
	if (line >= (int)lines) {
		line = lines - 1;
	}
	this->textBox = g_subtitleBoxes[data->lineStyles[data->language][line]];
	if (this->textBox == 4 && data->secondBoxFlags[data->language][line] != 0) {
		this->textBox = 5;
	}
	int status = GetWindowState(this->textBox);
	switch (status) {
	case 1:
	case 3:
		if (this->pageCountdown <= 0) {
			this->pageCountdown = data->pageFrames[data->language][this->line][this->page] - 1;
			if (this->pageCountdown < 0) {
				this->pageCountdown = 0;
			}
		}
		this->pageCountdown--;
		if (this->pageCountdown <= 0) {
			TurnPage(this->textBox);
			this->page++;
			if (status == 3) {
				if (this->line + 1 < (int)data->lineCounts[data->language]) {
					this->lineWait = this->data->lineWaits[this->data->language][this->line + 1] - 1;
				} else {
					this->lineWait = 0;
				}
				if (this->lineWait < 0) {
					this->lineWait = 0;
					return 0;
				}
			}
		}
		break;
	case 0: {
		this->line++;
		line = this->line;
		if (line >= (int)data->lineCounts[data->language]) {
			return 1;
		}
		this->page = 0;
		this->textBox = g_subtitleBoxes[data->lineStyles[data->language][line]];
		if (this->textBox == 4 && data->secondBoxFlags[data->language][line] != 0) {
			this->textBox = 5;
		}
		char * text = data->texts[line];
		if (text[0] == '$' && text[1] == 'e') {
			return 1;
		}
		int id = data->textIds[0][line];
		setShowText(this->textBox, id, data->charDelay, text, 0);
		if (g_eventMappings[findInEventMappingArray(this->eventId)].values[2] == 0) {
			return 0;
		}
		strcpy(buffer, "$n");
		strcat(buffer, g_talkSpeakerNames[data->language][id]);
		strcat(buffer, "$r$e$r");
		setShowText(5, id, 0, buffer, 0);
		return 0;
	}
	}
	return 0;
}

// Address: 0x00021B20
// Status: matching
// The point is declared at function scope: VC7 then keeps the load of the
// cue position below its memset, as the original does (a block-scope array
// lets it hoist the load above the zeroing).
// Runs the sound cues of an actor on this frame: starts a sound on its start
// frame (the event id plus 100 for sound 0x39), stops it on its stop frame,
// and moves it to the position of its cue (in world space for the first two
// actors, otherwise through the matrix of the actor).
void CEventPlayer::RunSoundCues(UINT entity) {
	EventEntity * actor = this->entities[entity];
	EventEntityRecord * record = actor->record;
	EventCues * cues = &record->cues;
	float point[3];
	for (UINT i = 0; i < cues->count; i++) {
		if (g_frame && cues->start[i] == this->frame) {
			UINT sound = cues->sound[i];
			if (sound == 0x39) {
				sound = this->data->eventId + 100;
			}
			actor->soundHandles[i] = playSound(sound, cues->volume[i], NULL);
		}
		UINT stop = cues->stop[i];
		if (g_frame && stop != 0 && stop == this->frame) {
			StopSound(actor->soundHandles[i]);
			actor->soundHandles[i] = -1;
		}
		if (entity >= 2) {
			if (this->data->moverFlags[actor->record->kind] != 0) {
				Progress * progress = this->data->parts[actor->record->kind]->object[0];
				PushIdentityMatrix();
				SetTranslateTransformedCoord(&actor->position.x);
				RotateY(actor->heading + actor->turn);
				if (this->data->pathTilts[actor->pathId] != 0) {
					RotateX(actor->pitch);
				}
				RotateZ(actor->roll);
				if (cues->model[i] != 0) {
					if (actor->resource < 0) {
						progress->Animate(0, 0);
					} else {
						progress->Animate((Motion *)this->data->resources[actor->resource], actor->resourceFrame);
					}
					progress->LoadMeshMatrix(cues->part[i]);
				}
				memset(point, 0, sizeof(point));
				SetTranslateTransformedCoord(&cues->position[i].x);
				TransformVertex(point, NULL);
				SetSoundPosition3D(actor->soundHandles[i], (D3DVECTOR *)point);
				PopMatrix();
			}
		} else {
			SetSoundPosition3D(actor->soundHandles[i], &cues->position[i]);
		}
	}
}

// Address: 0x00021D00
// Status: matching
// Called every frame: when a sound of the list starts on this frame, flips
// the audio pause and starts the next sound of the list, if it begins before
// the end of the event.
void CEventPlayer::UpdateSoundList() {
	EventSounds * sounds = &this->data->soundList;
	for (UINT i = 0; i < sounds->count; i++) {
		if (this->frame == sounds->frames[i]) {
			ResumeVoiceStream(this->audioPaused_MAYBE);
			this->audioPaused_MAYBE ^= 1;
			if (i < sounds->count - 1 && (UINT)sounds->frames[i + 1] < (UINT)this->data->frameCount) {
				RestartVoiceStream(this->audioPaused_MAYBE, sounds->list[i + 1]);
			}
			break;
		}
	}
}

// Address: 0x00021D90
// Status: matching
// The look values are handled by loops over the three slots: the clamp loop (`<= 2`, not unrolled) and the table
// loop (`< 3`, unrolled; VC7 keeps look.value[0] and [1] in ecx/edx, refreshes them after the clamp store and
// leaves [2] in memory). The model values are one zeroed array (memset gives xor eax, eax; mov edi, eax; mov edx, eax).
// Looks of an actor (the three values of look): applies the changes
// that start on this frame; for the players of update 2 it then hands the
// values to the player as indices of the tables (the first is the
// eyes, which close while the countdown of the actor runs) and as model
// values of the event data.
void CEventPlayer::UpdateLooks(UINT entity) {
	EventEntity * actor = this->entities[entity];
	EventEntityRecord * record = actor->record;
	UINT i;
	if (!g_frame) {
		return;   // the looks change on a frame, and the blink they show counts frames
	}
	if (!(this->data->hasResources > 0)) {
		return;
	}
	if (this->data->moverFlags[record->kind] == 0) {
		return;
	}
	for (i = 0; i < record->lookCount; i++) {
		if (record->lookFrame[i] == this->frame) {
			actor->look.value[record->lookSlot[i]] = record->lookValue[i];
		}
	}
	if (actor->record->hasPlayerModel == 0) {
		return;
	}
	if (this->data->updateFlags[actor->record->kind] != 2) {
		return;
	}
	EventLook look = actor->look;
	for (i = 0; i <= 2; i++) {
		if (look.value[i] >= 4) {
			look.value[i] = -1;
		}
	}
	if (look.value[0] == 0 && actor->blinkFrames > 0) {
		look.value[0] = 1;
	}
	for (i = 0; i < 3; i++) {
		if (look.value[i] >= 0) {
			look.value[i] = g_lookParts_MAYBE[i][look.value[i]];
		}
	}
	actor->player->SetPartModels(look.value[0], look.value[1], look.value[2]);
	struct PlayerModel * values[3];
	memset(values, 0, sizeof(values));
	if (actor->look.value[0] >= 4) {
		values[0] = this->data->firstLookModels[actor->look.value[0] - 4];
	}
	if (actor->look.value[1] >= 4) {
		values[1] = this->data->secondLookModels[actor->look.value[1] - 4];
	}
	if (actor->look.value[2] >= 4) {
		values[2] = this->data->thirdLookModels[actor->look.value[2] - 4];
	}
	actor->player->SetReplacementModels(values[0], values[1], values[2]);
}

// Address: 0x00021F30
// Status: matching
// Both calls are written out in each branch: VC7 merges the identical
// StartColourFade tails itself (one call after the if/else puts the colour in
// another register and moves the reload of this).
// Called every frame: starts the screen fades of the list that begin on this
// frame, from opaque to clear or the other way (black or white), over their
// duration.
void CEventPlayer::StartScreenFades() {
	EventFades * fades = &this->data->fades;
	CEventCamera * camera = (CEventCamera *)g_lpActMan->GetAction(eACTID_EVENTCHILD1);
	for (UINT i = 0; i < fades->count; i++) {
		if (this->frame == fades->frames[i]) {
			float speed = 1.0f / (float)fades->durations[i];
			BYTE from, to;
			if (fades->toBlack[i] == 0) {
				from = 0xFF;
				to = 0;
			} else {
				from = 0;
				to = 0xFF;
			}
			if (fades->white[i] == 0) {
				camera->SetColour(from << 24);
				camera->StartColourFade(to << 24, speed);
			} else {
				camera->SetColour(from << 24 | 0xFFFFFF);
				camera->StartColourFade(to << 24 | 0xFFFFFF, speed);
			}
		}
	}
}

// Address: 0x00022010
// Status: matching
// The point is declared at function scope, as in RunSoundCues, so that its
// zeroing comes before the load of the cue position.
// Runs the effect cues of an actor on this frame (the same as RunSoundCues,
// for the effects of the event data): makes the effect on its start frame,
// stops it on its stop frame, and places it with a position and a direction
// (as they are for the first two actors, otherwise through the matrix of
// the actor).
void CEventPlayer::RunEffectCues(UINT entity) {
	EventEntity * actor = this->entities[entity];
	EventEntityRecord * record = actor->record;
	EventEffects * effects = &record->effects;
	float point[3];
	for (UINT i = 0; i < effects->count; i++) {
		if (g_frame && effects->start[i] == this->frame) {
			actor->effectHandles[i] = MakeQuadSystemKind84FromAction((ParticleParams *)this->data->effectFiles[effects->kind[i]].file, 0, 0);
		}
		if (g_frame && effects->stop[i] == this->frame) {
			StopEffectEmission(actor->effectHandles[i]);
		}
		if (entity >= 2) {
			Progress * progress = this->data->parts[actor->record->kind]->object[0];
			if (progress != NULL) {
				PushIdentityMatrix();
				SetTranslateTransformedCoord(&actor->position.x);
				RotateY(actor->heading + actor->turn);
				if (this->data->pathTilts[actor->pathId] != 0) {
					RotateX(actor->pitch);
				}
				RotateZ(actor->roll);
				if (effects->model[i] != 0) {
					if (actor->resource < 0) {
						progress->Animate(0, 0);
					} else {
						progress->Animate((Motion *)this->data->resources[actor->resource], actor->resourceFrame);
					}
					progress->LoadMeshMatrix(effects->part[i]);
				}
				memset(point, 0, sizeof(point));
				SetTranslateTransformedCoord(&effects->position[i].x);
				TransformVertex(point, NULL);
				SetEffectDirection(actor->effectHandles[i], (D3DVECTOR *)point);
				TransformNormal(point, &effects->direction[i].x);
				SetEffectNormal(actor->effectHandles[i], (D3DVECTOR *)point);
				PopMatrix();
			}
		} else {
			SetEffectDirection(actor->effectHandles[i], &effects->position[i]);
			SetEffectNormal(actor->effectHandles[i], &effects->direction[i]);
		}
	}
}

// The tests that end cases 10 and 0xB of CEventPlayer::StepModelState; see its note.
// Quality: stand-in (a static __forceinline helper; plain inline does not give the bytes, and the tests written out in both cases as else-if chains take the helper's copy out of the fold)
static __forceinline void stepEnd7F(EventEntity * actor, int next) {
	if (next == 1) {
		actor->player->PlayAnimation(0x7F);
		actor->modelState = 0;
		return;
	}
	if (next == 4) {
		actor->modelState = 4;
		return;
	}
	if (next == 0xD) {
		actor->modelState = 0xD;
	}
}

// Address: 0x00022200
// Status: matching
// `next` is left uninitialized for a mode other than 0-3 (an original defect: VC7 then reads the dead slot of the first parameter, the
// original's `mov edi, [esp+0x14]`), and the mode tests read actor->pathValue itself (a mode local lets VC7 thread the tests
// into an else-if chain; the original tests all four). The counters test `<= 0` (test/jg) and case 2 calls in an if/else
// with the zero test first. The tests of cases 10 and 0xB are one inlined helper: its compare and store of 4 are the two uses
// that keep 4 in ebp, and case 0xB's PlayAnimation(0x7F) becomes `push 0x7F; jmp` into case 0xE's copy. Written out in both
// cases with a return in each test, that tail stays apart; as else-if chains the function matches, but the helper's copy
// leaves the object and the fold of the image moves. The tests of cases 7 and 6 are written out: a helper for them breaks
// case 6's merge.
// Steps the state of an actor that plays a player model: the state is set from
// the mode of the actor (pathValue) the first time, then each state starts a
// player animation (PlayAnimation) and waits for it (IsAnimationDone) before it
// goes to the next. Cases 7, 6 and 11 end in the same tests, which the
// original shares between them.
void CEventPlayer::StepModelState(UINT entityIndex) {
	EventEntity * actor = this->entities[entityIndex];
	int next = (int)entityIndex;   // what the Xbox reads for a mode other than 0-3
	if (actor->pathValue == 0) {
		next = 1;
	}
	if (actor->pathValue == 1) {
		next = 4;
	}
	if (actor->pathValue == 3) {
		next = 0xD;
	}
	if (actor->pathValue == 2) {
		next = 1;
		if (actor->speed != 0.0f) {
			next = 9;
		}
	}
	if (actor->modelState == -1) {
		actor->modelState = next;
	}
	switch (actor->modelState) {
	case 0:
		if (actor->player->IsAnimationDone() == 0) {
			actor->modelState = 1;
			return;
		}
		break;
	case 1:
		actor->player->PlayAnimation(6);
		actor->modelState = 2;
		return;
	case 2:
		if (actor->speed == 0.0f) {
			actor->player->PlayAnimation(0);
		} else {
			actor->player->PlayAnimation(6);
		}
		if (next == 4) {
			actor->modelState = 4;
			return;
		}
		if (next == 0xD) {
			actor->modelState = 0xD;
			return;
		}
		if (next == 9) {
			actor->modelState = 9;
			return;
		}
		return;
	case 3:
		if (actor->player->IsAnimationDone() == 0) {
			actor->modelState = 4;
			return;
		}
		break;
	case 4:
		actor->player->PlayAnimation(0x6A);
		actor->modelState = 5;
		return;
	case 5:
		if (actor->prevPosition.y > actor->position.y) {
			actor->modelState = 6;
			actor->stateFrames = 10;
			return;
		}
	case 7:
		if (next == 1) {
			actor->player->PlayAnimation(0x6C);
			actor->modelState = 0;
			return;
		}
		if (next == 9) {
			actor->modelState = 9;
			return;
		}
		if (next == 0xD) {
			actor->modelState = 0xD;
		}
		break;
	case 6:
		if (--actor->stateFrames <= 0) {
			actor->player->PlayAnimation(0x6B);
			actor->modelState = 7;
			actor->stateFrames = 0x3C;
			return;
		}
		if (next == 1) {
			actor->player->PlayAnimation(0x6C);
			actor->modelState = 0;
			return;
		}
		if (next == 9) {
			actor->modelState = 9;
			return;
		}
		if (next == 0xD) {
			actor->modelState = 0xD;
		}
		break;
	case 0xC:
		if (actor->player->IsAnimationDone() == 0) {
			actor->modelState = 0xD;
			return;
		}
		break;
	case 0xD:
		actor->player->PlayAnimation(0x18);
		actor->modelState = 0xE;
		return;
	case 0xE:
		if (next == 1) {
			actor->player->PlayAnimation(0x1F);
			actor->modelState = 0;
			return;
		}
		if (next == 4) {
			actor->player->PlayAnimation(0x1D);
			actor->modelState = 3;
			return;
		}
		if (next == 9) {
			actor->player->PlayAnimation(0x1F);
			actor->modelState = 8;
			return;
		}
		return;
	case 8:
		if (actor->player->IsAnimationDone() == 0) {
			actor->modelState = 9;
			return;
		}
		break;
	case 9:
		actor->player->PlayAnimation(0x7E);
		actor->modelState = 10;
		actor->stateFrames = 0xB4;
		return;
	case 10:
		if (--actor->stateFrames <= 0) {
			actor->player->PlayAnimation(0x80);
			actor->modelState = 0xB;
			return;
		}
		stepEnd7F(actor, next);
		break;
	case 0xB:
		stepEnd7F(actor, next);
		break;
	}
}

// Address: 0x00022530
// Status: matching
// Steps an actor that plays a player model: places the model (PlacePlayerAt)
// by the position and the angles of the actor, then plays the player
// animation, blended from two resources when the actor has two, or the voice
// lines of the player model by their frames.
// Every tick the model is placed and its pose's frame set (the player poses from them in its Exec1Event); the voice
// lines and the states that start the player's own animations go by 60 Hz frames.
// Original defect: when neither player file exists, `file` is never set (the
// original reads its stack slot, which holds the argument).
void CEventPlayer::StepPlayerActor(UINT entityIndex) {
	int angles[3] = { 0, 0, 0 };
	EventEntity * actor = this->entities[entityIndex];
	EventEntityRecord * record = actor->record;
	if (this->data->hasResources > 0 && this->data->moverFlags[record->kind] != 0 && record->hasPlayerModel != 0 && actor->player != NULL) {
		angles[0] = actor->pitch;
		angles[1] = actor->heading + actor->turn + 0x8000;
		// whether the actor moved is told on the 60 Hz frames, from one frame's place to the next's
		if (g_frame) {
			actor->speed = vDist(&actor->position, &actor->prevPosition);
			if (actor->speed > 0.0f) {
				actor->speed = 100.0f;
			}
		}
		actor->player->PlacePlayerAt(&actor->position, angles, actor->speed, 0.0f);
		if (actor->resource >= 0) {
			if (actor->secondResource < 0) {
				actor->player->SetPose((Motion *)this->data->resources[actor->resource], 0.0f, actor->resourceFrame);
				return;
			}
			Progress * file = NULL;   // the Xbox has the last FileGet's NULL here
			if (FileGet(eFILETYPE_CURRENT_PLAYER, actor->characterId, 0, 0) != NULL) {
				file = (Progress *)FileGet(eFILETYPE_CURRENT_PLAYER, actor->characterId, 0, 0);
			} else if (FileGet(eFILETYPE_PLAYER, actor->characterId, 0, 0) != NULL) {
				file = (Progress *)FileGet(eFILETYPE_PLAYER, actor->characterId, 0, 0);
			}
			if (file != NULL) {
				PoseTreeBlend(file->meshes, actor->blendedPose, 0,
					(Motion *)this->data->resources[actor->secondResource], actor->secondResourceFrame,
					(Motion *)this->data->resources[actor->resource], actor->resourceFrame, 1.0f - actor->blend);
				actor->player->SetPose(actor->blendedPose, 0.0f, 0);
				return;
			}
		} else if (g_frame && actor->voiceHold_MAYBE < 0) {
			if (actor->voiceLine < 0) {
				for (UINT i = 0; i < record->voiceCount; i++) {
					if (record->voiceStart[i] == (UINT)this->frame) {
						actor->voiceLine = i;
						actor->player->PlayAnimation(record->voiceAnimation[i]);
						break;
					}
				}
			} else if (record->voiceStop[actor->voiceLine] == (UINT)this->frame) {
				actor->voiceLine = -1;
			}
			if (actor->voiceLine < 0) {
				this->StepModelState(entityIndex);
			}
		}
	}
}

// Address: 0x00022770
// Status: matching
// Sets, for every part of every resource of the event, the draw state by the
// kind of the resource (0 and 1 take the texture stage key of that kind, 2 a
// fixed key) and the value GetRegionValue gives for the camera position (the
// light of the region the camera is in).
void CEventPlayer::SetDrawStates() {
	EventData * data = this->data;
	CEventCamera * camera = (CEventCamera *)g_lpActMan->GetAction(eACTID_EVENTCHILD1);
	if (data != NULL) {
		D3DVECTOR * position = (D3DVECTOR *)camera->cameraPosition;
		int handle = g_stageRegions.FindRegion(position, this->regionHandle);
		this->regionHandle = handle;
		float light = g_stageRegions.GetRegionValue(position, handle);
		for (UINT i = 0; i < data->hasResources; i++) {
			for (UINT j = 0; j < (UINT)data->partCount[i]; j++) {
				EventResourceObject * part = data->parts[i]->object[j];
				if (part != NULL) {
					switch (data->textureKeyKind[i]) {
					case 0:
						part->stage1Key = TextureKeyForKind(0);
						break;
					case 1:
						part->stage1Key = TextureKeyForKind(1);
						break;
					case 2:
						part->stage1Key = 0x299D7657;
						break;
					}
					part->stage1AlphaOffset = light;
				}
			}
		}
	}
}

// Address: 0x00022840
// Status: matching
// Quicksort of the depths (and with them the order of the actors) from first
// to last: mode 0 sorts ascending, any other mode descending. VC7 turns the
// second recursive call into a jump back to the top (tail recursion). The
// walks index this->depths and the first depth is read before the mode test
// (the original shares that compare between the two modes); a walking pointer
// or a local copy of this->depths swaps edx and edi throughout.
void CEventPlayer::SortDepths(int mode, int first, int last) {
	float pivot = (this->depths[first] + this->depths[last]) * 0.5f;
	int i = first;
	int j = last;
	if (first < last) {
		do {
			float depth = this->depths[i];
			if (mode == 0) {
				while (depth < pivot) {
					depth = this->depths[++i];
				}
				depth = this->depths[j];
				while (depth > pivot) {
					depth = this->depths[--j];
				}
			} else {
				while (depth > pivot) {
					depth = this->depths[++i];
				}
				depth = this->depths[j];
				while (depth < pivot) {
					depth = this->depths[--j];
				}
			}
			if (i >= j) {
				break;
			}
			float swapDepth = this->depths[i];
			int swapActor = this->order[i];
			this->depths[i] = this->depths[j];
			this->order[i] = this->order[j];
			this->depths[j] = swapDepth;
			this->order[j] = swapActor;
			i++;
			j--;
			if (i == j) {
				j++;
			}
		} while (i < j);
	}
	if (first < i - 1) {
		this->SortDepths(mode, first, i - 1);
	}
	if (last > j + 1) {
		this->SortDepths(mode, j + 1, last);
	}
}

// Address: 0x00022990
// Status: matching
// Ends the event's hold on the game: puts the camera back to the player
// (fades it in), resumes the audio, clears the six text lines and frees the
// actors with what each made (the animation buffer, the player model and the
// two owned players), then the event file if it was loaded for this event.
CEventPlayer::~CEventPlayer() {
	CEventCamera * camera = (CEventCamera *)g_lpActMan->GetAction(eACTID_EVENTCHILD1);
	if (camera != NULL) {
		camera->SetColour(0);
		camera->StartColourFade(0, 1.0f);
	}
	StopVoiceLines();
	pauseMusicVoiceStreams(0);
	PauseThirdADXTrack(0);
	EndWindow(0);
	EndWindow(1);
	EndWindow(2);
	EndWindow(3);
	EndWindow(4);
	EndWindow(5);
	if (this->entities != NULL) {
		for (UINT i = 0; i < this->data->entityCount; i++) {
			EventEntity * actor = this->entities[i];
			if (actor != NULL) {
				if (actor->blendedPose != NULL) {
					operator_delete_wrapper(actor->blendedPose);
				}
				if (actor->player != NULL) {
					delete actor->player;
				}
				if (actor->firstGrid != NULL) {
					delete actor->firstGrid;
				}
				if (actor->secondGrid != NULL) {
					delete actor->secondGrid;
				}
				delete actor;
			}
		}
		delete this->entities;
	}
	if (g_ownsEventFile_MAYBE != 0) {
		FileFree(eFILETYPE_EVENT, this->data->eventId);
	}
}

// Address: 0x00022AF0
// Status: matching
// The curve lookups convert in each arm of an if/else-if chain (the
// original's separate `fld before; jmp` copies are VC7's merged tails of
// those conversions; a result variable joined before one conversion keeps
// one copy, or keeps `before` on the FPU), and the two key values are one
// array per lookup: its own 8-byte slot, not shared with the other lookup.
// The interpolation is a ternary inside the conversion (an if/else with two
// conversions puts the loop index in ebx for the rest of the body), and
// `direction` is declared at the top of the loop body (in its block, VC7
// schedules the copy of x after the other two).
// Steps the actors from the third on to the current frame: keeps the last
// position, takes the new position, direction and path from the path
// animation, the turn and the roll from their key curves (degrees to 16 bit
// angles), the pitch from the direction for the kinds that tilt, and the
// resources that play.
static void StepActorAt(CEventPlayer * event, UINT i, int at) {
	{
		D3DVECTOR direction;
		EventEntity * actor = event->entities[i];
		event->SampleActor(i, at, &actor->position, &actor->pathId, &actor->direction, (DWORD *)&actor->pathValue, 0);
		EventEntityRecord * record = event->entities[i]->record;
		float frame = (float)at;
		int turn;
		if (record->turnCount <= 0) {
			turn = 0;
		} else {
			UINT k;
			for (k = 0; k < record->turnCount; k++) {
				if ((float)record->turnKeys[k] > frame) {
					break;
				}
			}
			float value[2];   // the values of the keys around the frame
			UINT beforeKey;
			if (k == 0) {
				value[0] = 0.0f;
				beforeKey = 0;
			} else {
				value[0] = (float)record->turnValues[k - 1];
				beforeKey = record->turnKeys[k - 1];
			}
			if (k >= record->turnCount) {
				turn = (int)(value[0] * (65536.0f / 360.0f));
			} else if (record->turnEased[k] == 0) {
				turn = (int)(value[0] * (65536.0f / 360.0f));
			} else {
				value[1] = (float)record->turnValues[k];
				UINT span = record->turnKeys[k] - beforeKey;
				turn = (int)(((float)span != 0.0f ? sub_scale_add(value[0], value[1], (frame - (float)beforeKey) / (float)span) : value[1]) * (65536.0f / 360.0f));
			}
		}
		actor->turn = turn;
		frame = (float)at;
		record = event->entities[i]->record;
		int roll;
		if (record->angleCount <= 0) {
			roll = 0;
		} else {
			UINT k;
			for (k = 0; k < record->angleCount; k++) {
				if ((float)record->angleKeys[k] > frame) {
					break;
				}
			}
			float value[2];   // the values of the keys around the frame
			UINT beforeKey;
			if (k == 0) {
				value[0] = 0.0f;
				beforeKey = 0;
			} else {
				value[0] = (float)record->angleValues[k - 1];
				beforeKey = record->angleKeys[k - 1];
			}
			if (k >= record->angleCount) {
				roll = (int)(value[0] * (65536.0f / 360.0f));
			} else if (record->angleEased[k] == 0) {
				roll = (int)(value[0] * (65536.0f / 360.0f));
			} else {
				value[1] = (float)record->angleValues[k];
				UINT span = record->angleKeys[k] - beforeKey;
				roll = (int)(((float)span != 0.0f ? sub_scale_add(value[0], value[1], (frame - (float)beforeKey) / (float)span) : value[1]) * (65536.0f / 360.0f));
			}
		}
		actor->roll = roll;
		actor->heading = event->ActorHeading(i);
		if (event->data->pathTilts[actor->pathId] != 0) {
			direction = actor->direction;
			vNormalized(&direction, &direction);
			actor->pitch = ACos(direction.y);
		}
	}
}

// The position alone of an actor at a frame
static void ActorPositionAt(CEventPlayer * event, UINT i, int at, D3DVECTOR * position) {
	EventEntity * actor = event->entities[i];
	int pathId;
	D3DVECTOR direction = actor->direction;
	DWORD value;
	event->SampleActor(i, at, position, &pathId, &direction, &value, 0);
}

// Every tick: each actor from the third on as the frame shown has it (StepActorAt), and between 60 Hz frames taken
// s_part of the way to where the next frame has it, unless that step is a cut. The position of the frame before is
// kept on the 60 Hz frames, for what tells a moving actor from a standing one.
void CEventPlayer::StepActors() {
	for (UINT i = 2; i < this->data->entityCount; i++) {
		EventEntity * actor = this->entities[i];
		if (g_frame) {
			// where the frame before had it: what position still holds, unless ticks since have moved it on
			if (g_step == 1.0f || s_before < 0) {
				actor->prevPosition = actor->position;
			} else {
				ActorPositionAt(this, i, s_before, &actor->prevPosition);
			}
		}
		StepActorAt(this, i, s_shown);
		if (g_frame && this->frame == 0) {
			actor->prevPosition = actor->position;
		}
		if (s_part > 0.0f) {
			EventEntity shown = *actor;
			StepActorAt(this, i, s_shown + 1);
			EventEntity next = *actor;
			*actor = shown;
			D3DVECTOR before = shown.position;
			D3DVECTOR after = next.position;
			if (s_shown > 0) {
				ActorPositionAt(this, i, s_shown - 1, &before);
			}
			if (s_shown + 2 < this->data->frameCount) {
				ActorPositionAt(this, i, s_shown + 2, &after);
			}
			if (!CameraJumps(&shown.position, &next.position, &before, &after)) {
				actor->position.x += (next.position.x - shown.position.x) * s_part;
				actor->position.y += (next.position.y - shown.position.y) * s_part;
				actor->position.z += (next.position.z - shown.position.z) * s_part;
				actor->turn = AnglePart(shown.turn, next.turn);
				actor->roll = AnglePart(shown.roll, next.roll);
				actor->heading = AnglePart(shown.heading, next.heading);
				actor->pitch = AnglePart(shown.pitch, next.pitch);
			}
		}
		this->ResourceFrames(i, s_shown, &actor->resource, (float *)&actor->resourceFrame);
	}
}

// Address: 0x00022E50
// Status: matching
// The random start reads actor->record at each use (a record local kept the
// register of the animation index for the record); the file id of a player is
// stored in each arm of its test, not through an id local.
// Loads the event data (the event file of the event id), makes the actors
// from its records, gives the actors from the third on the file of their
// player (from the global of the player slot, or the id of the event), makes
// their player models, loads the resources, and starts the animations of the
// actors that start on a random frame. The parameter is not used.
void CEventPlayer::LoadEventData(void * unused) {
	int angles[3] = { 0, 0, 0 };
	D3DVECTOR position = { 0.0f, 0.0f, 0.0f };
	EventData * data = (EventData *)FileGet(eFILETYPE_EVENT, this->eventId, 0, 0);
	this->data = data;
	this->entities = (EventEntity **)operator new(data->entityCount * sizeof(EventEntity *));
	for (UINT i = 0; i < this->data->entityCount; i++) {
		this->entities[i] = new EventEntity(&this->data->records[i]);
	}
	for (UINT i = 2; i < this->data->entityCount; i++) {
		EventEntity * actor = this->entities[i];
		actor->characterId = -1;
		UINT kind = actor->record->kind;
		if (this->data->updateFlags[kind] == 2) {
			int slot = data->playerSlot[kind];
			if (slot >= 0) {
				actor->characterId = g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE));
			} else {
				actor->characterId = data->characterIds[kind];
			}
		}
	}
	for (UINT i = 2; i < this->data->entityCount; i++) {
		EventEntity * actor = this->entities[i];
		EventEntityRecord * record = actor->record;
		if (this->data->updateFlags[record->kind] == 2 && record->hasPlayerModel != 0) {
			if (actor->characterId == -1) {
				this->data->moverFlags[record->kind] = 0;
			} else if (FileGet(eFILETYPE_CURRENT_PLAYER, actor->characterId, 0, 0) != NULL) {
				actor->player = new CPlayerHolder(actor->characterId, &position, angles, 0);
				actor->player->PlayAnimation(0);
			} else {
				this->data->moverFlags[actor->record->kind] = 0;
			}
		}
	}
	for (UINT i = 0; i < this->data->hasResources; i++) {
		this->LoadActorParts(i);
	}
	for (UINT i = 0; i < this->data->resourceFileCount; i++) {
		this->LoadActorFile(i);
	}
	for (UINT i = 0; i < this->data->entityCount; i++) {
		EventEntity * actor = this->entities[i];
		for (UINT j = 0; j < actor->record->resourceCount; j++) {
			if (this->data->resources[actor->record->resources[j]] != NULL && actor->record->resourceRandom[j] != 0) {
				actor->record->resourceLength[j] = (UINT)(g_fRng.get() * (float)((Motion *)this->data->resources[actor->record->resources[j]])->frames);
			}
		}
	}
	for (UINT i = 2; i < this->data->entityCount; i++) {
		EventEntity * actor = this->entities[i];
		actor->mover = this->data->updateFlags[actor->record->kind];
	}
}

// Address: 0x000231E0
// Status: matching
// Collects the actors from the third on with their depths (the z of their
// position in view space) and sorts them (SortDepths: first, mode, last).
void CEventPlayer::SortActors() {
	EventData * data = this->data;
	this->visibleCount = 0;
	for (int i = 0; i < (int)data->entityCount - 2; i++) {
		EventEntity * entity = this->entities[i + 2];
		D3DVECTOR position = entity->position;
		TransformVertex(&position.x, &position.x);
		this->depths[this->visibleCount] = position.z;
		this->order[this->visibleCount] = i + 2;
		this->visibleCount++;
	}
	if (this->visibleCount > 1) {
		this->SortDepths(1, 0, this->visibleCount - 1);
	}
}

// Address: 0x000232A0
// Status: matching
void CEventPlayer::DrawListEvent(unsigned phase) {
	StoreMatrix(this->matrix);
	switch (this->state) {
	case 2:
		switch (phase) {
		case 7:
		case 0xC:
			this->SortActors();
			this->SetDrawStates();
			this->m_fZ = -10.0f;
			return;
		case 8:
		case 0xD:
			for (int i = 0; i < this->visibleCount; i++) {
				this->DrawActorInOrder(this->order[i], phase);
			}
			break;
		case 0xF:
		case 0x10:
			this->SortActors();
			for (int i = 0; i < this->visibleCount; i++) {
				this->DrawActorInOrder(this->order[i], phase);
			}
			break;
		}
		break;
	}
}

extern const int g_subtitleBoxes[5];
// Address: 0x001C4B90
const int g_subtitleBoxes[5] = { 0, 1, 2, 3, 4 };

// Address: 0x001EBAE0
D3DRECT g_fullScreenRect_MAYBE = { 0, 0, 640, 480 };

// Address: 0x001EBAF0
EventPartSource g_partSources[25] = {
	{ (eFILETYPE)-1, 0, 0xffffffff, -1 },
	{ (eFILETYPE)-1, 0, 0xffffffff, -1 },
	{ (eFILETYPE)-1, 0, 0xffffffff, -1 },
	{ (eFILETYPE)5, 0xd, 1, -1 },
	{ (eFILETYPE)5, 2, 0, -1 },
	{ (eFILETYPE)5, 0xa, 0xb, -1 },
	{ (eFILETYPE)5, 5, 0xa, -1 },
	{ (eFILETYPE)5, 3, 4, -1 },
	{ (eFILETYPE)5, 5, 5, -1 },
	{ (eFILETYPE)5, 2, 3, -1 },
	{ (eFILETYPE)5, 2, 0xf, -1 },
	{ (eFILETYPE)5, 2, 0xf, -1 },
	{ (eFILETYPE)0xc, 0, 0, -1 },
	{ (eFILETYPE)5, 4, 8, 3 },
	{ (eFILETYPE)5, 8, 0xc, 1 },
	{ (eFILETYPE)5, 6, 0xd, -1 },
	{ (eFILETYPE)5, 6, 0x15, -1 },
	{ (eFILETYPE)5, 4, 8, 3 },
	{ (eFILETYPE)5, 8, 0xc, 1 },
	{ (eFILETYPE)5, 6, 0xd, -1 },
	{ (eFILETYPE)5, 0x10, 0x13, 3 },
	{ (eFILETYPE)5, 6, 0xd, -1 },
	{ (eFILETYPE)5, 2, 3, -1 },
	{ (eFILETYPE)5, 5, 2, 1 },
	{ (eFILETYPE)5, 0x10, 0x13, 3 }
};

typedef void (CEventPlayer::*DrawMoverFn)(int entity, int phase, Motion * animation, float frame);
typedef void (CEventPlayer::*LoadMoverFn)(UINT entity);
// Address: 0x001EBC80
LoadMoverFn g_loadMovers[28] = {
	0,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::MakeOwnedParts,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::UseFixedTextureKey,
	&CEventPlayer::MakeOwnedParts,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	0
};

typedef void (CEventPlayer::*UpdateMoverFn)(UINT entity);
// Address: 0x001EBCF0
UpdateMoverFn g_updateMovers[28] = {
	0,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::RandomCountdown,
	&CEventPlayer::RandomCountdown,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::AdvanceActorAnimation,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::DrawOwnedParts,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::Nop1Arg,
	&CEventPlayer::AdvanceFile2Animation,
	&CEventPlayer::DrawOwnedParts,
	&CEventPlayer::AdvanceFile11Animation,
	&CEventPlayer::AdvanceFile10Animation,
	0
};

// Address: 0x001EBD60
DrawMoverFn g_drawMovers[27] = {
	0,
	&CEventPlayer::SetKindAnimation,
	&CEventPlayer::DrawPlayerParts,
	&CEventPlayer::DrawMover3,
	&CEventPlayer::DrawWithFacingObject,
	&CEventPlayer::DrawMover5,
	&CEventPlayer::DrawMover6,
	&CEventPlayer::SetKindAnimation,
	&CEventPlayer::SetKindAnimation,
	&CEventPlayer::DrawMover9,
	&CEventPlayer::DrawMover10,
	&CEventPlayer::SetKindAnimation,
	&CEventPlayer::DrawWithFacingObject,
	&CEventPlayer::DrawMover13,
	&CEventPlayer::DrawMover14,
	&CEventPlayer::SetFirstPartAnimation,
	&CEventPlayer::SetFirstPartAnimation,
	&CEventPlayer::SetSecondPartAnimation,
	&CEventPlayer::DrawMover18,
	&CEventPlayer::DrawMover19,
	&CEventPlayer::DrawMover20,
	&CEventPlayer::SetFirstPartAnimation,
	&CEventPlayer::DrawWithFacingObjectAtFrame,
	&CEventPlayer::DrawMover23,
	&CEventPlayer::DrawMover24,
	&CEventPlayer::DrawMover25,
	&CEventPlayer::DrawMover26
};

// Address: 0x001EBDCC
int g_lookParts_MAYBE[3][4] = {
	{ 1, 2, 3, 4 },
	{ 5, 6, 7, 8 },
	{ 9, 0xa, 0xb, 0xc }
};

// Address: 0x001EBE00
char * g_soundBanks[57] = {
	"SOUND_BANK_PLAYER_CMN_1P", "SOUND_BANK_PLAYER_CMN_2P", "SOUND_BANK_PLAYER_CMN_3P", "SOUND_BANK_PLAYER_CMN_4P", "SOUND_BANK_PLAYER_1P", "SOUND_BANK_PLAYER_2P", "SOUND_BANK_PLAYER_3P", "SOUND_BANK_PLAYER_4P",
	"SOUND_BANK_SYSTEM", "SOUND_BANK_DJK", "SOUND_BANK_PLAYER_CMN", "SOUND_BANK_PLAYER_BEAT", "SOUND_BANK_PLAYER_GUM", "SOUND_BANK_PLAYER_CORN", "SOUND_BANK_PLAYER_COMBO", "SOUND_BANK_PLAYER_BOOGIE",
	"SOUND_BANK_PLAYER_GARAM", "SOUND_BANK_PLAYER_RHYTH", "SOUND_BANK_PLAYER_CUBE", "SOUND_BANK_PLAYER_YOYO", "SOUND_BANK_PLAYER_SODA", "SOUND_BANK_PLAYER_CLUTCH", "SOUND_BANK_PLAYER_JAZZ", "SOUND_BANK_PLAYER_PJAM",
	"SOUND_BANK_PLAYER_RAPID99", "SOUND_BANK_PLAYER_IMMORTALS", "SOUND_BANK_PLAYER_NOISETANK", "SOUND_BANK_PLAYER_LSHOCKERS", "SOUND_BANK_PLAYER_DRIDERS", "SOUND_BANK_PLAYER_ZEROBEAT", "SOUND_BANK_PLAYER_ROBOY", "SOUND_BANK_PLAYER_POTS",
	"SOUND_BANK_PLAYER_GOUJI", "SOUND_BANK_PLAYER_AKUMU", "SOUND_BANK_ENEMY_CMN", "SOUND_BANK_ENEMY_POLICE", "SOUND_BANK_ENEMY_SEARCHLIGHT", "SOUND_BANK_ENEMY_HAYASHI_GUN", "SOUND_BANK_ENEMY_HAYASHI_BLADE", "SOUND_BANK_ENEMY_ARMY",
	"SOUND_BANK_ENEMY_CAR", "SOUND_BANK_ENEMY_HELI", "SOUND_BANK_ENEMY_HARRIER", "SOUND_BANK_ENEMY_TANK", "SOUND_BANK_ENEMY_ROBO", "SOUND_BANK_ENEMY_NOISETANK", "SOUND_BANK_ENEMY_FIREKAIJIN", "SOUND_BANK_ENEMY_ARMKAIJIN",
	"SOUND_BANK_ENEMY_TRAIN", "SOUND_BANK_ENEMY_BOSS", "SOUND_BANK_PEOPLE", "SOUND_BANK_STAGE00", "SOUND_BANK_STAGE01", "SOUND_BANK_STAGE02", "SOUND_BANK_STAGE03", "SOUND_BANK_STAGE04",
	"SOUND_BANK_GARAGE"
};

// Address: 0x001EBEE4
float g_file14Position_MAYBE[3] = { 144.77585f, -658.3994f, 46.67175f };

// Address: 0x001EBEF0
float g_sphereOffsetMesh2_MAYBE[3] = { -0.002f, 2.026f, -0.0081f };

// Address: 0x001EBEFC
// Layout: stand-in (a three-float offset declared nine long to fill the space before the next data)
float g_sphereOffsetMesh1_MAYBE[9] = { -0.002f, 0.3996f, -0.6527f };

extern LightStack g_lightStack;
// Address: 0x00230D94
DWORD g_ownsEventFile_MAYBE = 0;

extern Inputs g_activeControllerInput_MAYBE;

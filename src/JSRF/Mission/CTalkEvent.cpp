/* JSRF Decompilation: JSRF/Mission/CTalkEvent.cpp
Object 0x0006CEE0-0x0006DA7F: CTalkEvent, the action
that plays a talk event: it loads the event file, shows its lines with the
speaker's name, plays the event sound and drives the player camera.

Object edges: the destructor (0x0006CEE0) and the constructor (0x0006D9A0)
share one ~CActBase EH block (0x001876B8); equal-content blocks belong to
~TalkCharLive before (0x00187698) and to CSprite (0x00187738) after. The
object ends with the constructor and its scalar deleting destructor, which VC7
emits last in an object (docs/layout.md); CPointRegistry (0x0006DA80) has
no tie to this class. Its data (g_talkCameraSets, the speaker name table
g_talkSpeakerNames with its strings, g_talkTextSounds and g_talkSpeakers) lie between the
other objects' contributions in .data and .rdata. The two constant tables are
defined behind the name table: the compiler puts an object's data out last
definition first, and the image has them ahead of the names' strings.

Definition order: the constructor is defined first (VC7 emits the first
vtable-storing function of a unit last); the rest follow the address order.
*/

#include <string.h>
#include "CTalkEvent.hpp"
#include "../Event/CFadeManager.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Core/TickRate.hpp"

void SampleCameraAnimSmooth(const CameraBlock * in, CameraAnim * anim, float frame, CameraBlock * out);   // CEventCamera.cpp

// The part of a frame PlaceCamera moves its animation on by: the tick's, or a whole frame's (Exec1Default)
static float s_cameraStep = 1.0f;

extern FRNG g_fRng;

// Event sound per text id (sound, parameter; -1 for none)
struct TalkTextSound {
	int sound;
	int param;
};

extern const TalkTextSound g_talkTextSounds[45];
extern const int g_talkSpeakers[6];

// Address: 0x0020C768
// Camera offsets per camera set
static TalkCameraSet g_talkCameraSets[4] = {
	{ { 0, 1, 2, 1 }, { -3.963399887084961f, 15.0f, 0.0f }, { 0.0f, 16.5f, -10.0f } },
	{ { 1, 0, 2, 1 }, { 0.0f, 15.0f, 0.0f }, { 0.0f, 16.5f, -3.0f } },
	{ { 0, 0, 2, 0 }, { 0.0f, 15.0f, 0.0f }, { 0.0f, 16.5f, 0.0f } },
	{ { 1, 1, 2, 0 }, { 0.0f, 15.0f, 0.0f }, { 0.0f, 16.5f, 0.0f } },
};

// Speaker names per variant of the event file (Shift-JIS)
// Address: 0x0020C808
char * g_talkSpeakerNames[6][45] = {
	{
		"\203r\201[\203g", "\203K\203\200", "\203R\201[\203\223", "\203R\203\223\203{", "\203u\203M\203B",
		"\203K\203\211\203\200", "\203\212\203Y", "\203L\203\205\201[\203u", "\203\210\201[\203\210\201[", "\203\134\201[\203_",
		"\203N\203\211\203b\203`", "\203W\203\203\203Y", "\203|\203C\203Y\203\223\203W\203\203\203\200", "\203\211\203s\203b\203h\202X\202X", "\203C\203\202\201[\203^\203\213\203Y",
		"\203m\203C\203Y\203^\203\223\203N", "\203h\203D\201[\203\200\203\211\203C\203_\201[\203Y", "\203\211\203u\203V\203\207\203b\203J\201[\203Y", "\203|\203b\203c", "\202c\202i\202j",
		"\214x\212\257", "\203w\203\212", "\220\355\216\324", "\203p\203g\203J\201[", "\214x\225\224",
		"\203P\201[\203T\203c\203\215\203{", "\227\312\216Y\214^\203m\203C\203Y\203^\203\223\203N", "\203T\203C\220\355\223\254\210\365", "\203n\203\212\203A\201[", "\203t\203@\203C\203A\211\366\220l",
		"\203A\201[\203\200\211\366\220l", "\203P\201[\203T\203c\203\215\203{", "\217d\221\225\215b\227\361\216\324\226C", "\223\203\201i\203\211\203X\203{\203X\201j", "\203[\203\215\203r\201[\203g",
		"\203\215\203{\203B", "\215\202\210\263\220\374\203o\203\212\203P\201[\203h", "\214\354\221\227\216\324", "\203T\201[\203`\203\211\203C\203g", "\202m\202s\201|\202R\202O\202O\202O",
		"\203S\203E\203W", "\203A\203N\203\200", "\213\340\202\314\203T\203C\222\312\220M\212\257", "\213\340\202\314\203T\203C\201F\203e\201[\203v\203\214\203R\201[\203_\201[", "\212\347\202\360\225\134\216\246\202\265\202\310\202\242",
	},
	{
		"Beat", "Gum", "Corn", "Combo", "Boogie",
		"Garam", "Rhyth", "Cube", "Yo-yo", "Soda",
		"Clutch", "Jazz", "Poison Jam", "Rapid 99", "Immortals",
		"Noise Tank", "Doom Riders", "Love Shockers", "Pots", "\202c\202i\202j",
		"\214x\212\257", "\203w\203\212", "\220\355\216\324", "\203p\203g\203J\201[", "\214x\225\224",
		"\203P\201[\203T\203c\203\215\203{", "\227\312\216Y\214^\203m\203C\203Y\203^\203\223\203N", "\203T\203C\220\355\223\254\210\365", "\203n\203\212\203A\201[", "\203t\203@\203C\203A\211\366\220l",
		"\203A\201[\203\200\211\366\220l", "\203P\201[\203T\203c\203\215\203{", "\217d\221\225\215b\227\361\216\324\226C", "\223\203\201i\203\211\203X\203{\203X\201j", "Zero Beat",
		"Roboy", "\215\202\210\263\220\374\203o\203\212\203P\201[\203h", "\214\354\221\227\216\324", "\203T\201[\203`\203\211\203C\203g", "NT-3000",
		"Gouji", "A\245KU\245MU", "\213\340\202\314\203T\203C\222\312\220M\212\257", "\213\340\202\314\203T\203C\201F\203e\201[\203v\203\214\203R\201[\203_\201[", "\212\347\202\360\225\134\216\246\202\265\202\310\202\242",
	},
	{
		"Beat", "Gum", "Corn", "Combo", "Boogie",
		"Garam", "Rhyth", "Cube", "Yo-yo", "Soda",
		"Clutch", "Jazz", "Poison Jam", "Rapid 99", "Immortals",
		"Noise Tank", "Doom Riders", "Love Shockers", "Pots", "\202c\202i\202j",
		"\214x\212\257", "\203w\203\212", "\220\355\216\324", "\203p\203g\203J\201[", "\214x\225\224",
		"\203P\201[\203T\203c\203\215\203{", "\227\312\216Y\214^\203m\203C\203Y\203^\203\223\203N", "\203T\203C\220\355\223\254\210\365", "\203n\203\212\203A\201[", "\203t\203@\203C\203A\211\366\220l",
		"\203A\201[\203\200\211\366\220l", "\203P\201[\203T\203c\203\215\203{", "\217d\221\225\215b\227\361\216\324\226C", "\223\203\201i\203\211\203X\203{\203X\201j", "Zero Beat",
		"Roboy", "\215\202\210\263\220\374\203o\203\212\203P\201[\203h", "\214\354\221\227\216\324", "\203T\201[\203`\203\211\203C\203g", "NT-3000",
		"Gouji", "A\245KU\245MU", "\213\340\202\314\203T\203C\222\312\220M\212\257", "\213\340\202\314\203T\203C\201F\203e\201[\203v\203\214\203R\201[\203_\201[", "\212\347\202\360\225\134\216\246\202\265\202\310\202\242",
	},
	{
		"Beat", "Gum", "Corn", "Combo", "Boogie",
		"Garam", "Rhyth", "Cube", "Yo-yo", "Soda",
		"Clutch", "Jazz", "Poison Jam", "Rapid 99", "Immortals",
		"Noise Tank", "Doom Riders", "Love Shockers", "Pots", "\202c\202i\202j",
		"\214x\212\257", "\203w\203\212", "\220\355\216\324", "\203p\203g\203J\201[", "\214x\225\224",
		"\203P\201[\203T\203c\203\215\203{", "\227\312\216Y\214^\203m\203C\203Y\203^\203\223\203N", "\203T\203C\220\355\223\254\210\365", "\203n\203\212\203A\201[", "\203t\203@\203C\203A\211\366\220l",
		"\203A\201[\203\200\211\366\220l", "\203P\201[\203T\203c\203\215\203{", "\217d\221\225\215b\227\361\216\324\226C", "\223\203\201i\203\211\203X\203{\203X\201j", "Zero Beat",
		"Roboy", "\215\202\210\263\220\374\203o\203\212\203P\201[\203h", "\214\354\221\227\216\324", "\203T\201[\203`\203\211\203C\203g", "NT-3000",
		"Gouji", "A\245KU\245MU", "\213\340\202\314\203T\203C\222\312\220M\212\257", "\213\340\202\314\203T\203C\201F\203e\201[\203v\203\214\203R\201[\203_\201[", "\212\347\202\360\225\134\216\246\202\265\202\310\202\242",
	},
	{
		"Beat", "Gum", "Corn", "Combo", "Boogie",
		"Garam", "Rhyth", "Cube", "Yo-yo", "Soda",
		"Clutch", "Jazz", "Poison Jam", "Rapid 99", "Immortals",
		"Noise Tank", "Doom Riders", "Love Shockers", "Pots", "\202c\202i\202j",
		"\214x\212\257", "\203w\203\212", "\220\355\216\324", "\203p\203g\203J\201[", "\214x\225\224",
		"\203P\201[\203T\203c\203\215\203{", "\227\312\216Y\214^\203m\203C\203Y\203^\203\223\203N", "\203T\203C\220\355\223\254\210\365", "\203n\203\212\203A\201[", "\203t\203@\203C\203A\211\366\220l",
		"\203A\201[\203\200\211\366\220l", "\203P\201[\203T\203c\203\215\203{", "\217d\221\225\215b\227\361\216\324\226C", "\223\203\201i\203\211\203X\203{\203X\201j", "Zero Beat",
		"Roboy", "\215\202\210\263\220\374\203o\203\212\203P\201[\203h", "\214\354\221\227\216\324", "\203T\201[\203`\203\211\203C\203g", "NT-3000",
		"Gouji", "A\245KU\245MU", "\213\340\202\314\203T\203C\222\312\220M\212\257", "\213\340\202\314\203T\203C\201F\203e\201[\203v\203\214\203R\201[\203_\201[", "\212\347\202\360\225\134\216\246\202\265\202\310\202\242",
	},
	{
		"Beat", "Gum", "Corn", "Combo", "Boogie",
		"Garam", "Rhyth", "Cube", "Yo-yo", "Soda",
		"Clutch", "Jazz", "Poison Jam", "Rapid 99", "Immortals",
		"Noise Tank", "Doom Riders", "Love Shockers", "Pots", "\202c\202i\202j",
		"\214x\212\257", "\203w\203\212", "\220\355\216\324", "\203p\203g\203J\201[", "\214x\225\224",
		"\203P\201[\203T\203c\203\215\203{", "\227\312\216Y\214^\203m\203C\203Y\203^\203\223\203N", "\203T\203C\220\355\223\254\210\365", "\203n\203\212\203A\201[", "\203t\203@\203C\203A\211\366\220l",
		"\203A\201[\203\200\211\366\220l", "\203P\201[\203T\203c\203\215\203{", "\217d\221\225\215b\227\361\216\324\226C", "\223\203\201i\203\211\203X\203{\203X\201j", "Zero Beat",
		"Roboy", "\215\202\210\263\220\374\203o\203\212\203P\201[\203h", "\214\354\221\227\216\324", "\203T\201[\203`\203\211\203C\203g", "NT-3000",
		"Gouji", "A\245KU\245MU", "\213\340\202\314\203T\203C\222\312\220M\212\257", "\213\340\202\314\203T\203C\201F\203e\201[\203v\203\214\203R\201[\203_\201[", "\212\347\202\360\225\134\216\246\202\265\202\310\202\242",
	},
};

// Address: 0x001CC198
extern const TalkTextSound g_talkTextSounds[45] = {
	{ 11, 0 },
	{ 12, 0 },
	{ 13, 0 },
	{ 14, 0 },
	{ 15, 0 },
	{ 16, 0 },
	{ 17, 0 },
	{ 18, 0 },
	{ 19, 0 },
	{ 20, 0 },
	{ 21, 0 },
	{ 22, 0 },
	{ 23, 0 },
	{ 24, 0 },
	{ 25, 0 },
	{ 26, 0 },
	{ 28, 0 },
	{ 27, 0 },
	{ 31, 0 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ 29, 0 },
	{ 30, 0 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
	{ 32, 0 },
	{ 33, 0 },
	{ -1, -1 },
	{ -1, -1 },
	{ -1, -1 },
};

// Address: 0x001CC300
// Speaker per speaker index of a line; GetWindowState gives its state
extern const int g_talkSpeakers[6] = { 0, 1, 2, 3, 4, 5 };

// Address: 0x0006D9A0
// Status: matching
// Clears the members, takes the event id and, with a camera mode, places the
// camera matrices from the matrix argument.
CTalkEvent::CTalkEvent(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, UINT eventId, int mode, float * matrix, int * responses) :
	CActBase(lpParent, ActID, ActFlag) {
	memset(&this->reserved_MAYBE, 0, sizeof(CTalkEvent) - sizeof(CActBase));
	this->eventId = eventId;
	this->mappingIndex = getTalkEventMappingIndex(eventId);
	this->startWait = 30;
	this->endWait = 30;
	this->responses = responses;
	this->line = -1;
	this->active_MAYBE = 1;
	this->mode = mode;
	if (mode >= 0) {
		this->BuildCameraMatrices(matrix);
	}
	StopAllSounds();
}

// Address: 0x0006CEE0
// Status: matching
// Stops the talk text and the voices of the speakers that were used.
CTalkEvent::~CTalkEvent() {
	SetBarsTarget(0);
	for (int i = 0; i < 6; i++) {
		if (this->windowOpen[i]) {
			EndWindow(g_talkSpeakers[i]);
		}
	}
	if (this->lineStrings != NULL) {
		delete this->lineStrings;
	}
}

// Address: 0x0006CF80
// Status: matching
// Takes the loaded event file: line data and camera animations.
void CTalkEvent::LoadEventFile() {
	TalkEventFile * file = (TalkEventFile *)FileGet((eFILETYPE)8, this->eventId, 0, 0);
	this->file = file;
	this->count = file->lineCount[file->variant];
	if (this->count != 0) {
		this->lineStrings = (char * *)operator new(this->count * sizeof(char *));
		for (UINT i = 0; i < this->count; i++) {
			this->lineStrings[i] = file->lineStrings[i];
		}
	}
	if (file->textIds[file->variant] != NULL) {
		this->texts = file->textIds[0];
	}
	for (int k = 0; k < 4; k++) {
		this->anims[k] = file->anims[k];
		this->frameCounts[k] = (float)file->anims[k]->frameCount;
		this->animInputs[k] = file->animInputs[k];
	}
	this->roll = file->roll;
}

// Address: 0x0006D0E0
// Status: matching
// Advances the lines: waits startWait frames first; when the speaker is done
// (state 0) shows the next line with the speaker's name and starts its voice;
// while it talks (state 1 or 3) without a camera, counts down the parts.
// Returns TRUE when there are no more lines.
// this->texts[this->line] is written out at each use: through a pointer local
// VC7 keeps the text id in a register, where the original reloads it.
BOOL CTalkEvent::AdvanceLine() {
	TalkEventFile * file = this->file;
	if (this->texts == NULL) {
		return TRUE;
	}
	if (this->startWait != 0) {
		this->startWait--;
		return FALSE;
	}
	int line = this->line;
	if (line < 0) {
		line = 0;
	}
	if (line >= (int)file->lineCount[file->variant]) {
		line = file->lineCount[file->variant] - 1;
	}
	int speaker = g_talkSpeakers[file->lineSpeakers[file->variant][line]];
	switch (GetWindowState(speaker)) {
	case 0: {
		this->line++;
		if (this->line >= (int)this->count) {
			return TRUE;
		}
		this->part = 0;
		int next = g_talkSpeakers[file->lineSpeakers[file->variant][this->line]];
		if (next == 4 && file->lineAltSpeakers[file->variant][line] != 0) {
			next = 5;
		}
		if (!(this->file->flags & 2) && this->mode >= 0) {
			if (this->texts[this->line] != 0x2C) {
				char buffer[0x100];
				strcpy(buffer, "$n");
				strcat(buffer, g_talkSpeakerNames[this->file->variant][this->texts[this->line]]);
				strcat(buffer, "$r$e$r");
				setShowText(5, this->texts[this->line], 0, buffer, 0);
				int i;
				for (i = 0; i < 6; i++) {
					if (g_talkSpeakers[i] == 5) {
						break;
					}
				}
				if (i < 6) {
					this->windowOpen[i] = TRUE;
				}
			}
		}
		ShowMessageWithResponses(next, this->texts[this->line], file->charDelay, this->lineStrings[this->line], this->mode >= 0, this->responses);
		int j;
		for (j = 0; j < 6; j++) {
			if (g_talkSpeakers[j] == next) {
				break;
			}
		}
		if (j < 6) {
			this->windowOpen[j] = TRUE;
		}
		break;
	}
	case 1:
	case 3:
		if (this->mode < 0) {
			if (this->delay == 0) {
				this->delay = this->file->lineDelays[this->file->variant][this->line][this->part];
			}
			if (--this->delay <= 0) {
				TurnPage(speaker);
				this->part++;
				return FALSE;
			}
		}
		break;
	}
	return FALSE;
}

// Address: 0x0006D370
// Status: matching
// Builds the two camera matrices: at the player and at the matrix position,
// both turned to face along the line between them.
void CTalkEvent::BuildCameraMatrices(float * matrix) {
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
	D3DVECTOR target;
	PushMatrix();
	LoadMatrix(matrix);
	GetTranslate((float *)&target);
	PopMatrix();
	D3DVECTOR position = player->position;
	D3DVECTOR delta;
	delta.x = position.x - target.x;
	delta.y = 0.0f;
	delta.z = position.z - target.z;
	vNormalized(&delta, &delta);
	int angle = ASin(-delta.z);
	if (-delta.x < 0.0f) {
		angle = -angle;
	}
	PushIdentityMatrix();
	SetTranslateTransformedCoord((float *)&position);
	RotateY(angle);
	StoreMatrix(this->matrices[0]);
	PopMatrix();
	PushIdentityMatrix();
	SetTranslateTransformedCoord((float *)&target);
	RotateY(angle);
	StoreMatrix(this->matrices[1]);
	PopMatrix();
	this->fpOffset = g_talkCameraSets[this->cameraSet].fpOffset;
	this->positionOffset = g_talkCameraSets[this->cameraSet].positionOffset;
	this->frameStart_MAYBE = 0;
}

// Address: 0x0006D4C0
// Status: matching
// Places the player camera from the camera animation of the mode and the
// matrix of the index, advances the animation frame and sets the camera roll.
// The y of the first-person offset is cleared before x is copied, as in the
// original store order.
void CTalkEvent::PlaceCamera(int matrixIndex) {
	float roll = 0.0f;
	PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(eACTID_PLAYERCAMERA_MIN);
	PushMatrix();
	int k;
	if (this->mode <= 1) {
		k = matrixIndex + this->mode * 2;
	} else {
		k = matrixIndex + this->mode * 2 - 6;
		if (this->mode < 3) {
			k = matrixIndex;
		}
	}
	CameraBlock block;
	SampleCameraAnimSmooth(this->animInputs[k], (CameraAnim *)this->anims[k], this->frame, &block);
	D3DVECTOR position;
	position.x = block.position.x + this->positionOffset.x;
	position.y = block.position.y;
	if (this->mode <= 1 || this->mode >= 3) {
		position.y = block.position.y + this->positionOffset.y;
	}
	position.z = block.position.z + this->positionOffset.z;
	LoadMatrix(this->matrices[matrixIndex]);
	TransformVertex((float *)&position, (float *)&position);
	camera->trackingCameraPos = position;
	camera->pos = position;
	*(D3DVECTOR *)camera->cameraPosition = position;
	*(D3DVECTOR *)camera->savedCameraPosition_MAYBE = position;
	position.y = 0.0f;
	position.x = this->fpOffset.x;
	if (this->mode <= 1 || this->mode >= 3) {
		position.y = this->fpOffset.y;
	}
	position.z = this->fpOffset.z;
	LoadMatrix(this->matrices[1]);
	TransformVertex((float *)&position, (float *)&position);
	camera->fpCameraPos = position;
	camera->target = position;
	*(D3DVECTOR *)camera->cameraTarget = position;
	*(D3DVECTOR *)camera->savedCameraTarget_MAYBE = position;
	PopMatrix();
	// the random roll is drawn on the 60 Hz frames, as many times a frame as it was, and kept for the ticks between
	BOOL keepRoll = FALSE;
	switch (this->roll) {
	case 1:
		roll = 30.0f;
		break;
	case 2:
		roll = -30.0f;
		break;
	case 3:
		if (!g_frame) {
			keepRoll = TRUE;
			break;
		}
		roll = 30.0f;
		if (g_fRng.get() < 0.5f) {
			roll = -30.0f;
		}
		break;
	}
	if (!keepRoll) {
		int angle = (int)(roll * 182.04445f);
		camera->finalRoll = angle;
		camera->roll = angle;
		camera->cameraRoll = angle;
		camera->savedCameraRoll_MAYBE = angle;
	}
	this->frame += 1.0f * s_cameraStep;
	float last = (float)this->anims[k]->frameCount - 1.0f;
	if (this->frame > last) {
		this->frame = last;
	}
	camera->finalFov = block.fov;
	camera->cameraFov = block.fov;
	camera->savedCameraFov_MAYBE = block.fov;
}

// Address: 0x0006D770
// Status: matching
// States: 0 waits for the event file, 2 and 3 start the voices and the event
// sound, 4 runs the lines and switches the camera set when the speaker starts
// (camera mode 0-1) or at once (mode 3 and above); after the last line and
// endWait more frames it fades out and deletes itself.
// The lines, the waits and the sounds go by 60 Hz frames; the camera is placed every tick (Exec1Default).
void CTalkEvent::Exec0Default() {
	TICK_EVERY(this);
	if (!g_frame) {
		return;
	}
	switch (this->state) {
	case 0:
		if (FileCheck((eFILETYPE)8, this->eventId)) {
			this->LoadEventFile();
			this->state++;
		}
		break;
	case 1:
		this->state = 2;
		break;
	case 2:
		StopAllSounds();
		this->state++;
		break;
	case 3:
		if (this->texts != NULL && g_talkTextSounds[*this->texts].sound >= 0) {
			playSound(g_talkTextSounds[*this->texts].sound, g_talkTextSounds[*this->texts].param, NULL);
		}
		this->state++;
		break;
	case 4: {
		BOOL done = this->AdvanceLine();
		int speaker = g_talkSpeakers[this->file->lineSpeakers[this->file->variant][0]];
		if (this->mode <= 1) {
			int talking = GetWindowState(speaker);
			if (talking == 1 || talking == 3) {
				this->speakerStarted = TRUE;
			}
			if (this->cameraSet == 0 && this->speakerStarted && talking == 2) {
				this->cameraSet = 1;
				this->frame = 0.0f;
				this->fpOffset = g_talkCameraSets[1].fpOffset;
				this->positionOffset = g_talkCameraSets[1].positionOffset;
				g_lpActMan->SetGlobal((eGLOBAL)0x197, 1);
			}
		} else if (this->mode >= 3) {
			this->cameraSet = 1;
			this->frame = 0.0f;
			this->fpOffset = g_talkCameraSets[1].fpOffset;
			this->positionOffset = g_talkCameraSets[1].positionOffset;
		}
		if (done && GetWindowState(speaker) == 0 && --this->endWait <= 0) {
			SetFadeEndColour(0, 1.0f / 60.0f);
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
		break;
	}
	}
}

// Address: 0x0006D970
// Status: matching
// With a camera mode, places the camera (twice in state 4).
// Every tick the camera's animation moves on by the tick's share of what it moved in a frame (two frames' keys in
// state 4, one before it). From camera mode 3 on Exec0Default sets the animation back to its start every frame, so
// the camera stands on one key: it is placed on the 60 Hz frames, by whole frames, and stays there between them.
void CTalkEvent::Exec1Default() {
	if (this->mode != -1) {
		if (this->file == NULL) {
			return;   // a tick before the first 60 Hz frame, which loads the file
		}
		s_cameraStep = g_step;
		if (this->state == 4 && this->mode >= 3) {
			if (!g_frame) {
				return;
			}
			s_cameraStep = 1.0f;
		}
		if (this->state == 4) {
			this->PlaceCamera(this->cameraSet);
		}
		this->PlaceCamera(this->cameraSet);
		s_cameraStep = 1.0f;
	}
}

// Address: 0x0006DA60
// Status: matching
// CTalkEvent::`scalar_deleting_destructor', generated with the vtable
// by the constructor.

// Slots 4 and 5: not in this object's code; folded into the identical bodies
// at 0x000AECC0 (CActBase::callExec0Default) and 0x000AEE80
inline void CTalkEvent::Exec0Event() {
	this->Exec0Default();
}

inline void CTalkEvent::Exec1Event() {
	this->Exec1Default();
}

/* JSRF PC port: JSRF/Core/TickRate.cpp
The tick rate (TickRate.hpp): the host says it (jsrf.ini, "logic"), the actions made for it are known by their vtables.
*/

#include <math.h>
#include "TickRate.hpp"
#include "../Event/Action.hpp"
#include "../Stage/CSysColiManager.hpp"
#include "../Input/PadHost.hpp"

extern "C" int HostTickRate(void);

int g_tickRate = 60;
float g_tickStep = 1.0f;
BOOL g_tick60 = TRUE;

static UINT s_tick;
static const void * s_converted[1024];            // open addressing by the vtable's address
static UINT s_pressed[4], s_released[4];          // since the last 60 Hz frame
static UINT s_tickPressed[4], s_tickReleased[4];  // of this tick, while an action of the 60 Hz frames runs
static BOOL s_entered;
float g_colliderStep = 1.0f;
float g_step = 1.0f;
BOOL g_frame = TRUE;

void TickRateBegin() {
	int rate = HostTickRate();
	if (rate != 120 && rate != 240 && rate != 480) rate = 60;
	if (rate != g_tickRate) s_tick = 0;   // changed in play: the next tick starts a 60 Hz frame
	g_tickRate = rate;
	g_tickStep = 60.0f / rate;
	UINT per = rate / 60;
	s_tick++;
	// the first tick of each 60 Hz frame runs every action: what the others register (the stage, objects, triggers) and
	// decide is there for all of the frame's ticks, as on the Xbox, where a frame registers it all before anything moves
	g_tick60 = s_tick % per == 1 % per;
}

BOOL g_draw60 = TRUE;
float g_drawStep = 1.0f;
BOOL g_drawFollows = TRUE;

void TickRateDraw(BOOL drawn) {
	static BOOL s_drawn60;
	static float s_since;
	if (g_tick60) s_drawn60 = FALSE;
	s_since += g_tickStep;
	if (!drawn) return;
	g_draw60 = !s_drawn60;
	s_drawn60 = TRUE;
	g_drawStep = s_since < 4.0f ? s_since : 4.0f;
	s_since = 0.0f;
}

static UINT Slot(const void * p) {
	return (UINT)(((size_t)p >> 3) * 2654435761u) >> 22;   // 0..1023
}

void TickRateConvert(const void * vtable) {
	for (UINT i = Slot(vtable), n = 0; n < 1024; i = (i + 1) & 1023, n++) {
		if (s_converted[i] == vtable) return;
		if (s_converted[i] == NULL) {
			s_converted[i] = vtable;
			return;
		}
	}
}

static BOOL Converted(const CActBase * lpAct) {
	const void * vtable = *(const void * const *)lpAct;
	for (UINT i = Slot(vtable), n = 0; n < 1024; i = (i + 1) & 1023, n++) {
		if (s_converted[i] == vtable) return TRUE;
		if (s_converted[i] == NULL) return FALSE;
	}
	return FALSE;
}

BOOL TickRateRuns(const CActBase * lpAct) {
	return g_tick60 || Converted(lpAct);
}

void TickRateEvery(const CActBase * action) {
	TickRateConvert(*(const void * const *)action);
	g_step = g_colliderStep = g_tickStep;
	g_frame = g_tick60;
}

float TickApproach(float k) {
	if (g_step == 1.0f) return k;
	return 1.0f - (float)pow(1.0 - k, (double)g_step);
}

int TickWhole(float * rest, float perFrame) {
	if (g_step == 1.0f) return (int)perFrame;
	float x = (float)(int)perFrame * g_step + *rest;
	int whole = (int)x;
	*rest = x - (float)whole;
	return whole;
}

// Floats by owner and slot. A value stays its owner's for as long as the owner asks for it: it is given to another
// only once it has not been asked for in four seconds (its owner is gone), and then it starts at zero. Classes keep more
// than rests here (a heading of the frame before, a once-a-frame mark), so a live value is never handed over: when a
// car's stored heading was, the car read a heading of zero and rolled over onto its side.
static struct Rest { const void * owner; int slot; float value; UINT used; } s_rests[65536];

float * TickRest(const void * owner, int slot) {
	UINT i = (UINT)((((size_t)owner >> 3) + (size_t)slot * 40503u) * 2654435761u) >> 16;
	Rest * free = NULL, * oldest = NULL;
	for (UINT n = 0; n < 64; n++, i = (i + 1) & 65535) {
		Rest * r = &s_rests[i];
		if (r->owner == owner && r->slot == slot) {
			r->used = s_tick;
			return &r->value;
		}
		if (free == NULL && (r->owner == NULL || s_tick - r->used > (UINT)g_tickRate * 4)) free = r;
		if (oldest == NULL || s_tick - r->used > s_tick - oldest->used) oldest = r;
	}
	Rest * r = free != NULL ? free : oldest;
	r->owner = owner;
	r->slot = slot;
	r->value = 0.0f;
	r->used = s_tick;
	return &r->value;
}

void TickRateInputRead() {
	for (UINT i = 0; i < 4; i++) {
		s_pressed[i] |= g_inputs[i].pressedButtonMask;
		s_released[i] |= g_inputs[i].releasedButtonMask;
	}
}

#ifdef __ARM_ARCH_7A__   // (the Vita)
extern "C" void HostProfileEnter(void * object, int draw);   // vita/src/prof_vita.cpp
extern "C" void HostProfileLeave(void);
#define PROFILE_ENTER(object) HostProfileEnter((void *)object, 0)
#define PROFILE_LEAVE() HostProfileLeave()
#else
#define PROFILE_ENTER(object)
#define PROFILE_LEAVE()
#endif

BOOL TickRateEnter(const CActBase * lpAct) {
	if (Converted(lpAct)) {
		PROFILE_ENTER(lpAct);
		g_step = g_colliderStep = g_tickStep;
		g_frame = g_tick60;
		return TRUE;
	}
	g_step = g_colliderStep = 1.0f;
	g_frame = TRUE;
	if (!g_tick60) return FALSE;
	PROFILE_ENTER(lpAct);
	if (g_tickRate != 60) {
		for (UINT i = 0; i < 4; i++) {
			s_tickPressed[i] = g_inputs[i].pressedButtonMask;
			s_tickReleased[i] = g_inputs[i].releasedButtonMask;
			g_inputs[i].pressedButtonMask = s_pressed[i];
			g_inputs[i].releasedButtonMask = s_released[i];
		}
		g_activeControllerInput_MAYBE.pressedButtonMask = s_pressed[g_activeController_MAYBE];
		g_activeControllerInput_MAYBE.releasedButtonMask = s_released[g_activeController_MAYBE];
		s_entered = TRUE;
	}
	return TRUE;
}

void TickRateLeave() {
	PROFILE_LEAVE();
	g_step = g_colliderStep = 1.0f;   // outside the actions (the managers' work on a 60 Hz frame)
	g_frame = TRUE;
	if (!s_entered) return;
	s_entered = FALSE;
	for (UINT i = 0; i < 4; i++) {
		g_inputs[i].pressedButtonMask = s_tickPressed[i];
		g_inputs[i].releasedButtonMask = s_tickReleased[i];
	}
	g_activeControllerInput_MAYBE.pressedButtonMask = s_tickPressed[g_activeController_MAYBE];
	g_activeControllerInput_MAYBE.releasedButtonMask = s_tickReleased[g_activeController_MAYBE];
}

void TickRateInputFrameEnd() {
	if (!g_tick60) return;
	for (UINT i = 0; i < 4; i++) s_pressed[i] = s_released[i] = 0;
}

// QueryObjects forgets, each time it runs, who stands on each object (pointCnt) and grinds each object's rail (hitCnt).
// The player says so once a 60 Hz frame and the object reads it at the start of the next one, as on the Xbox, where
// QueryObjects ran once between the two: the counts are kept over the ticks between.
static UINT s_pointCnt[1024], s_hitCnt[1024];

void TickRateQueryObjects() {
	CSysColiManager * m = &g_collisionManager;
	UINT points = 0, hits = 0;
	for (ObjectCollisionEntry * e = m->objectCollisionEntryList; e != NULL && points < 1024; e = e->next)
		s_pointCnt[points++] = e->collision != NULL ? e->collision->pointCnt : 0;
	for (ObjectGrindPathNode * r = m->objectGrindPaths; r != NULL && hits < 1024; r = r->next)
		s_hitCnt[hits++] = r->hitCnt;
	m->calledDuringExec();
	points = hits = 0;
	for (ObjectCollisionEntry * e = m->objectCollisionEntryList; e != NULL && points < 1024; e = e->next, points++)
		if (e->collision != NULL) e->collision->pointCnt = s_pointCnt[points];
	for (ObjectGrindPathNode * r = m->objectGrindPaths; r != NULL && hits < 1024; r = r->next, hits++)
		r->hitCnt = s_hitCnt[hits];
}

// JSRF_TRACE: what each thing a player touched this 60 Hz frame read of the player's move (its strength as a hit), logged
// to compare the update rates: the same run must give the same strengths at every rate
extern "C" int HostTraceOn(void);
extern void HostLog(const char * format, ...);
void TickRateTraceHits() {
	if (!HostTraceOn()) return;
	for (ColliderSphereQuery * q = g_collisionManager.colliderSphereQueries; q != NULL; q = q->next) {
		if (q->collider->parts[0].type == 0) continue;   // a player's own
		for (ColliderResult * r = q->results; r != NULL; r = r->next) {
			if (r->otherType > 1) continue;
			float x = r->otherOffset.x, y = r->otherOffset.y, z = r->otherOffset.z;
			HostLog("hit: type %u at %.1f %.1f %.1f strength %.4f", q->collider->parts[0].type,
			        q->collider->parts[0].sphere.x, q->collider->parts[0].sphere.y, q->collider->parts[0].sphere.z,
			        (float)sqrt(x * x + y * y + z * z));
			break;
		}
	}
}

void TickRateResetQueries() {
	CSysColiManager * m = &g_collisionManager;
	m->queries = NULL;
	m->queriesTail = &m->queries;
	m->colliderSphereQueries = NULL;
	m->colliderCylinderQueries = NULL;
	m->colliderBoxQueries = NULL;
	m->colliderSphereQueriesEnd = &m->colliderSphereQueries;
	m->colliderCylinderQueriesEnd = &m->colliderCylinderQueries;
	m->colliderBoxQueriesEnd = &m->colliderBoxQueries;
	m->stageTraceCnt = 0;
	m->grindPathTraceCnt = 0;
	m->objectTraceCnt = 0;
	m->objectGrindPathTraceCnt = 0;
}

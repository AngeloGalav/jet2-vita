/* JSRF Decompilation: JSRF/Effect/CParticleSystem.cpp
Object 0x0005F6B0-0x000656CF: the effects of the game. A
system of textured quads (a particle emitter, CParticleSystem) and the action 0xE8
that keeps the systems as its children (CEffectManager), with the
functions that reach both from outside.

Order. The file starts with the system's constructor and the members that
update a system. They use the small members written behind them and the
helpers at the end of the file, so they wait, and with them everything that
makes or runs a system: the first pass is the small members, the action and
its wrappers (0x0005F6B0-0x00060C90); the rest follows in the order it is
written in, with the action's scalar deleting destructor at its constructor's
place among them (0x00062010) and the system's last, after its destructor.
*/

#include "../Musashi.hpp"
#include "../Core/DrawDistance.hpp"
#include "../Mission/Progress.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Core/FRNG.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../Core/TickRate.hpp"
#include <math.h>

// port: in a race session (Player/NetGhost.cpp) the particles have random numbers of their own. Which particles a
// machine makes depends on what its camera sees, and the game's generator is the players' too (g_fRng): a racer's
// sparks in one machine's view would give every racer after them other numbers there than in the next machine's.
extern "C" int HostRaceBegun(void);   // host/online.cpp
// (Mission/CGizaProgress_MAYBE.cpp's flicker likewise.)
static FRNG s_fxRng;
FRNG & NetFxRng() { return HostRaceBegun() ? s_fxRng : g_fRng; }
#define g_fRng NetFxRng()

// What a system keeps between the ticks of a 60 Hz frame (Core/TickRate.hpp), in bytes of its own that nothing else
// uses (pad_0x1534, zeroed with the rest by the constructor): the particles' ages, the lives and the counts stay in
// whole frames, stepped on the tick that starts a frame, and the ticks between move what moves by their share.
struct ParticleTick {
	float phase;     // the part of a frame done since the ages were last counted (0 on a frame's first tick, and at 60 Hz)
	int   running;   // the system was seen since the frame before this one: its ticks between move the particles
	int   batch;     // particles this frame makes, when they are spread over its ticks
	int   made;      // of them, made so far
};
static inline ParticleTick * tickOf(CParticleSystem * system) {
	return (ParticleTick *)system->pad_0x1534;
}

// The total size of the systems (a sum of memorySize). Only this object uses it,
// and it is file-scope static: VC7 then knows member stores cannot alias it,
// which moves its stores and loads in Allocate and the destructor.
// Address: 0x00251DC0
static int s_systemsSize = 0;

// The random row or angle EmitParticle draws for a particle.
// Address: 0x00251DC4
USHORT g_particleRandom = 0;

// Helpers, defined at the end of the file
static float blend(float t, float start, float end);
static int blendInt(float t, int start, int end);
static int angleOf(float t, float range);
static inline void freeParticle(Particle * particle);

extern CMGameGL * g_pMGameGLInterface;
extern CDrawFactory * g_drawFactory;
extern CQuadBatch * g_quadBatch;

// The system of quads //////////////////////////////////////////////////////////

// Slots 12, 13 and 15: not in this object's code; folded into the identical
// bodies at 0x000B3DE0 (CActBase::callDrawDefault) and 0x000AECC0
inline void CParticleSystem::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}
inline void CParticleSystem::Exec0UncoveredPause() {
	this->Exec0Default();
}
inline void CParticleSystem::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// The first and last settings of a blending system, normalized direction
// (inlined into the constructor; the parameter is the original's temporary).
static inline void setStartParams(CParticleSystem * system, ParticleParams params) {
	system->paramsStart = params;
	vNormalized(&system->paramsStart.direction, &system->paramsStart.direction);
	system->blendsSettings = 1;
}

static inline void setEndParams(CParticleSystem * system, ParticleParams params) {
	system->paramsEnd = params;
	vNormalized(&system->paramsEnd.direction, &system->paramsEnd.direction);
	system->blendsSettings = 1;
}

// Address: 0x00060CB0
// Status: matching
// Both sets of settings go through one 0x66C stack temporary: the by-value
// parameter of an inline helper (setStartParams, setEndParams). A block-scope
// copy gives the same code but is 8-byte aligned in the frame, which moves
// every slot and the unwind function's saved `this`.
// A system of quads. `settings` is the first set of settings; a second set
// (endSettings) makes the system blend from the one to the other (BlendSettings).
// The settings are changed: kind 1 becomes kind 2. The count of particles is
// capped at what the settings need at most.
CParticleSystem::CParticleSystem(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, ParticleParams * settings, ParticleParams * endSettings, int size) : CActBase(lpParent, ActID, ActFlag) {
	memset(&reserved_MAYBE, 0, sizeof *this - sizeof(CActBase));
	int count = settings->count;
	params.count = count;
	int needed = ((settings->trailLength + 1) * settings->life * settings->emitRate) / 60 + 1;
	if (endSettings) {
		int neededEnd = ((endSettings->trailLength + 1) * (endSettings->life + 1) * endSettings->emitRate) / 60 + 1;
		if (needed <= neededEnd) {
			needed = neededEnd;
		}
	}
	if (count > needed) {
		params.count = needed;
	}
	params.kind = settings->kind;
	memorySize = size;
	if (params.kind == 1) {
		settings->kind = 2;
		params.kind = 2;
	}
	Allocate();
	SetParams(*settings);
	if (endSettings) {
		setStartParams(this, *settings);
		setEndParams(this, *endSettings);
	}
	enabled = 1;
	drawnSinceUpdate = -1;
}

// Address: 0x00060E80
// Status: matching
// Blends the settings in force between the ones the system started with and
// the ones it ends with, by settingsBlend (0 the start, 1 the end): the numbers
// that can change over the life of a system. Counts are truncated.
void CParticleSystem::BlendSettings() {
	int i = 0;
	do {
		this->params.sizes[i * 3] = blend(this->settingsBlend, this->paramsStart.sizes[i * 3], this->paramsEnd.sizes[i * 3]);
		this->params.sizes[i * 3 + 1] = blend(this->settingsBlend, this->paramsStart.sizes[i * 3 + 1], this->paramsEnd.sizes[i * 3 + 1]);
		this->params.colours[i * 4] = blendInt(this->settingsBlend, this->paramsStart.colours[i * 4], this->paramsEnd.colours[i * 4]);
		this->params.colours[i * 4 + 1] = blendInt(this->settingsBlend, this->paramsStart.colours[i * 4 + 1], this->paramsEnd.colours[i * 4 + 1]);
		this->params.colours[i * 4 + 2] = blendInt(this->settingsBlend, this->paramsStart.colours[i * 4 + 2], this->paramsEnd.colours[i * 4 + 2]);
		this->params.colours[i * 4 + 3] = blendInt(this->settingsBlend, this->paramsStart.colours[i * 4 + 3], this->paramsEnd.colours[i * 4 + 3]);
		i++;
	} while (i < 3);
	this->params.wind[0] = blend(this->settingsBlend, this->paramsStart.wind[0], this->paramsEnd.wind[0]);
	this->params.wind[1] = blend(this->settingsBlend, this->paramsStart.wind[1], this->paramsEnd.wind[1]);
	this->params.wind[2] = blend(this->settingsBlend, this->paramsStart.wind[2], this->paramsEnd.wind[2]);
	this->params.spawnRadius = blend(this->settingsBlend, this->paramsStart.spawnRadius, this->paramsEnd.spawnRadius);
	this->params.emitRate = blendInt(this->settingsBlend, this->paramsStart.emitRate, this->paramsEnd.emitRate);
	this->params.spread = blend(this->settingsBlend, this->paramsStart.spread, this->paramsEnd.spread);
	this->params.life = blendInt(this->settingsBlend, this->paramsStart.life, this->paramsEnd.life);
	this->params.speed = blend(this->settingsBlend, this->paramsStart.speed, this->paramsEnd.speed);
	this->params.speedRange = blend(this->settingsBlend, this->paramsStart.speedRange, this->paramsEnd.speedRange);
	this->params.followEmitter_MAYBE = blend(this->settingsBlend, this->paramsStart.followEmitter_MAYBE, this->paramsEnd.followEmitter_MAYBE);
	this->params.gravity = blend(this->settingsBlend, this->paramsStart.gravity, this->paramsEnd.gravity);
	this->params.bounce = blend(this->settingsBlend, this->paramsStart.bounce, this->paramsEnd.bounce);
	this->params.windFactor = blend(this->settingsBlend, this->paramsStart.windFactor, this->paramsEnd.windFactor);
	this->params.frameLength = blendInt(this->settingsBlend, this->paramsStart.frameLength, this->paramsEnd.frameLength);
	this->params.trailLength = blendInt(this->settingsBlend, this->paramsStart.trailLength, this->paramsEnd.trailLength);
	this->params.trailScale = blend(this->settingsBlend, this->paramsStart.trailScale, this->paramsEnd.trailScale);
	this->params.floorFriction = blend(this->settingsBlend, this->paramsStart.floorFriction, this->paramsEnd.floorFriction);
	this->params.bounceRange = blend(this->settingsBlend, this->paramsStart.bounceRange, this->paramsEnd.bounceRange);
	this->params.trailFade = blendInt(this->settingsBlend, this->paramsStart.trailFade, this->paramsEnd.trailFade);
	this->params.sizeScale = blend(this->settingsBlend, this->paramsStart.sizeScale, this->paramsEnd.sizeScale);
	float t = this->settingsBlend;
	this->params.startDelay = blendInt(t, this->paramsStart.startDelay, this->paramsEnd.startDelay);
}

// Address: 0x000612D0
// Status: matching
// The two exits that delete the system are one block in the original: VC7
// merges the identical tails itself. A goto to one shared exit gives the same
// layout but other registers (edx/eax swapped in the second flag test).
// Counts the particles' ages up (each frame, when the system keeps them) and
// frees the ones that reached their life; a system that frees its last one
// after it has made them all (bit 2 of the flags of its kind) deletes itself.
void CParticleSystem::AgeParticles() {
	if (this->agesOutOfView) {
		for (int i = 0; i < (int)this->params.count; i++) {
			Particle * particle = this->particles[i];
			if (particle) {
				particle->age++;
				if (particle->life >= 0 && particle->age >= particle->life) {
					freeParticle(particle);
					this->particles[i] = NULL;
					this->aliveCount--;
					if ((g_effectKinds[this->effectKind].flags & 4) && this->aliveCount <= 0 && this->emitDuration >= 0 && this->emitElapsed >= this->emitDuration) {
						this->SetDelete(this);
						this->SetDeleteChild(this->m_lpChild);
						return;
					}
				}
			}
		}
	}
	int made = this->emitDuration;
	if (made < 0) {
		this->emitElapsed = this->emitElapsed + 1;
	} else if (this->emitElapsed < made) {
		this->emitElapsed = this->emitElapsed + 1;
	}
	if ((g_effectKinds[this->effectKind].flags & 4) && this->emissionStopped == 0 && this->aliveCount <= 0 && made >= 0 && this->emitElapsed >= made) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		return;
	}
	this->age++;
}

// Address: 0x000613F0
// Status: matching
// The age is read through a particle pointer at each test (VC7 loads it once):
// an `age` local made VC7 give the particle pointer a register of its own,
// which shifted every later scratch register (as in ParticleCoord). The
// channels of the two blends are USHORT, at function scope, and the plain
// colours are packed straight from the settings: int channels shared with
// the plain branches (or USHORT ones per block) kept the first channel in ebx
// and spilled the third, or swapped the spill slot of the first channel with
// the conversion temporaries' (the original homes it in the dead `index`
// slot). The pack is written in each branch; Sin/Cos(angleOf(t, 90.0f)) at each use.
// The colour (ARGB) of the particle `index` by its age: the first colour of
// the settings up to colourTimes[0], a move to the second one (colourModes[0]: 0 linear,
// 1 sine, 2 cosine) up to colourTimes[1], the second colour up to colourTimes[2],
// a move to the third up to colourTimes[3] (colourModes[1]) and the third after.
// The alpha is scaled by distanceFade unless it is 1.
// A mode other than 0 to 2 leaves the channels uninitialized (original defect).
DWORD CParticleSystem::ParticleColour(int index) {
	Particle * particle = this->particles[index];
	USHORT a;
	USHORT b;
	USHORT c_;
	USHORT d;
	DWORD colour;
	// between frames the age is a frame's part further on: the tests take the frame it is on its way to, the blends
	// the part (0 at 60 Hz, where age is the particle's)
	float part = tickOf(this)->phase;
	int age = particle->age;
	if (part > 0.0f) {
		age++;
		part -= 1.0f;
	}
	if (age <= this->params.colourTimes[0]) {
		colour = ((this->params.colours[0] << 8 | this->params.colours[1]) << 8 | this->params.colours[2]) << 8 | this->params.colours[3];
	} else if (age <= this->params.colourTimes[1]) {
		float t = ((float)(age - this->params.colourTimes[0]) + part) / (this->params.colourTimes[1] - this->params.colourTimes[0]);
		switch (this->params.colourModes[0]) {
		case 0:
			a = (int)(this->params.colours[0] * (1.0f - t) + this->params.colours[4] * t);
			b = (int)(this->params.colours[1] * (1.0f - t) + this->params.colours[5] * t);
			c_ = (int)(this->params.colours[2] * (1.0f - t) + this->params.colours[6] * t);
			d = (int)(this->params.colours[3] * (1.0f - t) + this->params.colours[7] * t);
			break;
		case 1:
			a = (int)(Sin(angleOf(t, 90.0f)) * (this->params.colours[4] - this->params.colours[0]) + this->params.colours[0]);
			b = (int)(Sin(angleOf(t, 90.0f)) * (this->params.colours[5] - this->params.colours[1]) + this->params.colours[1]);
			c_ = (int)(Sin(angleOf(t, 90.0f)) * (this->params.colours[6] - this->params.colours[2]) + this->params.colours[2]);
			d = (int)(Sin(angleOf(t, 90.0f)) * (this->params.colours[7] - this->params.colours[3]) + this->params.colours[3]);
			break;
		case 2:
			a = (int)((1.0f - Cos(angleOf(t, 90.0f))) * (this->params.colours[4] - this->params.colours[0]) + this->params.colours[0]);
			b = (int)((1.0f - Cos(angleOf(t, 90.0f))) * (this->params.colours[5] - this->params.colours[1]) + this->params.colours[1]);
			c_ = (int)((1.0f - Cos(angleOf(t, 90.0f))) * (this->params.colours[6] - this->params.colours[2]) + this->params.colours[2]);
			d = (int)((1.0f - Cos(angleOf(t, 90.0f))) * (this->params.colours[7] - this->params.colours[3]) + this->params.colours[3]);
			break;
		}
		colour = ((a << 8 | b) << 8 | c_) << 8 | d;
	} else if (age <= this->params.colourTimes[2]) {
		colour = ((this->params.colours[4] << 8 | this->params.colours[5]) << 8 | this->params.colours[6]) << 8 | this->params.colours[7];
	} else if (age <= this->params.colourTimes[3]) {
		float t = ((float)(age - this->params.colourTimes[2]) + part) / (this->params.colourTimes[3] - this->params.colourTimes[2]);
		switch (this->params.colourModes[1]) {
		case 0:
			a = (int)(this->params.colours[4] * (1.0f - t) + this->params.colours[8] * t);
			b = (int)(this->params.colours[5] * (1.0f - t) + this->params.colours[9] * t);
			c_ = (int)(this->params.colours[6] * (1.0f - t) + this->params.colours[10] * t);
			d = (int)(this->params.colours[7] * (1.0f - t) + this->params.colours[11] * t);
			break;
		case 1:
			a = (int)(Sin(angleOf(t, 90.0f)) * (this->params.colours[8] - this->params.colours[4]) + this->params.colours[4]);
			b = (int)(Sin(angleOf(t, 90.0f)) * (this->params.colours[9] - this->params.colours[5]) + this->params.colours[5]);
			c_ = (int)(Sin(angleOf(t, 90.0f)) * (this->params.colours[10] - this->params.colours[6]) + this->params.colours[6]);
			d = (int)(Sin(angleOf(t, 90.0f)) * (this->params.colours[11] - this->params.colours[7]) + this->params.colours[7]);
			break;
		case 2:
			a = (int)((1.0f - Cos(angleOf(t, 90.0f))) * (this->params.colours[8] - this->params.colours[4]) + this->params.colours[4]);
			b = (int)((1.0f - Cos(angleOf(t, 90.0f))) * (this->params.colours[9] - this->params.colours[5]) + this->params.colours[5]);
			c_ = (int)((1.0f - Cos(angleOf(t, 90.0f))) * (this->params.colours[10] - this->params.colours[6]) + this->params.colours[6]);
			d = (int)((1.0f - Cos(angleOf(t, 90.0f))) * (this->params.colours[11] - this->params.colours[7]) + this->params.colours[7]);
			break;
		}
		colour = ((a << 8 | b) << 8 | c_) << 8 | d;
	} else {
		colour = ((this->params.colours[8] << 8 | this->params.colours[9]) << 8 | this->params.colours[10]) << 8 | this->params.colours[11];
	}
	if (this->distanceFade != 1.0f) {
		colour = ((USHORT)(int)((float)(colour >> 24) * this->distanceFade) << 24) + (colour & 0xFFFFFF);
	}
	return colour;
}

// Address: 0x000619D0
// Status: matching
// The age is read through a particle pointer at each test, as in
// ParticleColour: with an `age` local (or the full expression at each test)
// VC7 gives the particle pointer a register of its own and every later
// scratch register moves one step in the eax/ecx/edx rotation. `result +=`
// before the return places `pop edi` as the original does.
// One coordinate (axis 0 to 2) of the position of the particle `index`: it
// moves from the first of three values of the settings (0x2B8) to the second
// between times[0][axis] and times[1][axis], stays, moves to the third between
// times[2][axis] and times[3][axis] (modes[][axis]: 0 linear, 1 sine, 2 cosine)
// and is back at the first after. Added to the particle's base (coordOffsets).
float CParticleSystem::ParticleCoord(int index, int axis) {
	float result = 0.0f;
	Particle * particle = this->particles[index];
	// the age between frames, as in ParticleColour
	float part = tickOf(this)->phase;
	int age = particle->age;
	if (part > 0.0f) {
		age++;
		part -= 1.0f;
	}
	if (age <= this->params.times[0][axis]) {
		result = this->params.sizes[axis];
	} else if (age <= this->params.times[1][axis]) {
		float t = ((float)(age - this->params.times[0][axis]) + part) / (this->params.times[1][axis] - this->params.times[0][axis]);
		switch (this->params.modes[0][axis]) {
		case 0:
			result = (1.0f - t) * this->params.sizes[axis] + t * this->params.sizes[3 + axis];
			break;
		case 1:
			result = (this->params.sizes[3 + axis] - this->params.sizes[axis]) * Sin(angleOf(t, 90.0f)) + this->params.sizes[axis];
			break;
		case 2:
			result = (this->params.sizes[3 + axis] - this->params.sizes[axis]) * (1.0f - Cos(angleOf(t, 90.0f))) + this->params.sizes[axis];
			break;
		}
	} else if (age <= this->params.times[2][axis]) {
		result = this->params.sizes[3 + axis];
	} else if (age <= this->params.times[3][axis]) {
		float t = ((float)(age - this->params.times[2][axis]) + part) / (this->params.times[3][axis] - this->params.times[2][axis]);
		switch (this->params.modes[1][axis]) {
		case 0:
			result = (1.0f - t) * this->params.sizes[3 + axis] + t * this->params.sizes[6 + axis];
			break;
		case 1:
			result = (this->params.sizes[6 + axis] - this->params.sizes[3 + axis]) * Sin(angleOf(t, 90.0f)) + this->params.sizes[3 + axis];
			break;
		case 2:
			result = (this->params.sizes[6 + axis] - this->params.sizes[3 + axis]) * (1.0f - Cos(angleOf(t, 90.0f))) + this->params.sizes[3 + axis];
			break;
		}
	} else {
		result = this->params.sizes[axis];
	}
	result += this->coordOffsets[axis + index * 3];
	return result;
}

// Address: 0x00061C10
// Status: matching
// The square of the length is a float local (otherwise VC7 reorders the
// product and shares y * y with the divisor), and the first square of the
// divisors of the y and x cases is a local too (otherwise the sum's operands
// swap). q and other are assigned after their declarations (keeps the copies),
// and the second angle reuses `angle` (its stack slot).
// A random vector for a particle: a vector perpendicular to `direction`
// (in the plane of two of its non-zero components) of a random length between
// two of the settings, turned about `direction` by a random angle (stored in
// spawnAngle); with radialSpawn_MAYBE set, then about a vector perpendicular to
// `direction` by a random angle of up to 360 degrees; moved to the system's
// position unless the settings are relative (localSpace).
D3DVECTOR CParticleSystem::RandomPerpendicular(D3DVECTOR direction) {
	D3DVECTOR result;
	result.x = 0.0f;
	result.y = 0.0f;
	result.z = 0.0f;
	float length = (this->params.spawnRadius - this->params.spawnRange[0]) * g_fRng.get() + this->params.spawnRange[0];
	if (direction.y != 0.0f) {
		float squared = length * length;
		float divisor = direction.y * direction.y;
		result.x = FSqrt(squared * direction.y * direction.y / (divisor + direction.x * direction.x));
		result.z = 0.0f;
		result.y = direction.x / direction.y * result.x * -1.0f;
	} else if (direction.z != 0.0f) {
		float squared = length * length;
		result.x = FSqrt(squared * direction.z * direction.z / (direction.z * direction.z + direction.x * direction.x));
		result.y = 0.0f;
		result.z = direction.x / direction.z * result.x * -1.0f;
	} else if (direction.x != 0.0f) {
		float squared = length * length;
		float divisor = direction.y * direction.y;
		result.y = FSqrt(squared * direction.x * direction.x / (divisor + direction.x * direction.x));
		result.z = 0.0f;
		result.x = direction.y / direction.x * result.y * -1.0f;
	}
	float angle = (this->params.spawnRange[2] - this->params.spawnRange[1]) * g_fRng.get() + this->params.spawnRange[1];
	Quat q;
	q = AxisAngle(direction, angle);
	this->spawnAngle = angle;
	PushIdentityMatrix();
	Quaternion((MGLQUATERNION *)&q);
	TransformNormal(&result.x, &result.x);
	PopMatrix();
	if (this->params.radialSpawn_MAYBE) {
		D3DVECTOR other;
		other = Perpendicular(direction);
		angle = g_fRng.get() * 360.0f;
		q = AxisAngle(other, angle);
		PushIdentityMatrix();
		Quaternion((MGLQUATERNION *)&q);
		TransformNormal(&result.x, &result.x);
		PopMatrix();
	}
	if (this->params.localSpace == 0) {
		result.x = result.x + this->params.position.x;
		result.y = result.y + this->params.position.y;
		result.z = result.z + this->params.position.z;
	}
	return result;
}


// Address: 0x00061F10
// Status: matching
// Collects the particles in front of the camera (depth along the view matrix
// at 0x94 not negative) into the sort keys and sorts them far to near.
void CParticleSystem::CollectVisible() {
	this->sortCount = 0;
	for (int i = 0; i < (int)this->params.count; i++) {
		Particle * particle = this->particles[i];
		if (particle) {
			D3DVECTOR p = particle->position;
			if (this->params.localSpace == 1) {
				p.x = p.x + this->params.position.x;
				p.y = p.y + this->params.position.y;
				p.z = p.z + this->params.position.z;
			}
			float depth = p.z * this->cameraMatrix[10] + p.y * this->cameraMatrix[6] + p.x * this->cameraMatrix[2] + this->cameraMatrix[14];
			if (!(depth < 0.0f)) {
				this->sortKeys[this->sortCount] = depth;
				this->sortOrder[this->sortCount] = i;
				this->sortCount++;
			}
		}
	}
	if (this->sortCount > 1) {
		Sort(1, 0, this->sortCount - 1);
	}
}



// The small members ///////////////////////////////////////////////////////////

// Address: 0x0005F6B0
// Status: matching
// Gives the system its number and allocates the arrays of its particles,
// zeroed; which arrays there are depends on the way the quads are drawn
// (kind 0 and 1 also make the CMGameGL buffer at 0x48).
// The store of s_systemsSize is scheduled after the member store because the
// total is a file-scope static (it cannot alias this->handle).
void CParticleSystem::Allocate() {
	s_systemsSize += this->memorySize;
	int id = g_systemCounter;
	this->handle = id;
	g_systemCounter = ++id;
	if (id < 0) {
		g_systemCounter = 0;
	}
	this->particles = (Particle * *)operator new(this->params.count * sizeof(Particle *));
	memset(this->particles, 0, this->params.count * sizeof(Particle *));
	this->previousPositions = (D3DVECTOR *)operator new(this->params.count * sizeof(D3DVECTOR));
	memset(this->previousPositions, 0, this->params.count * sizeof(D3DVECTOR));
	this->previousRadii = (float *)operator new(this->params.count * sizeof(float));
	memset(this->previousRadii, 0, this->params.count * sizeof(float));
	switch (this->params.kind) {
	case 0:
		g_pMGameGLInterface->CreateBuffers(0x42, this->params.count, 0, 0, &this->vertexBuffer);
		this->points = (PointVertex *)operator new(this->params.count * sizeof(PointVertex));
		memset(this->points, 0, this->params.count * sizeof(PointVertex));
		break;
	case 1:
		g_pMGameGLInterface->CreateBuffers(0x142, this->params.count * 6, 0, 0, &this->vertexBuffer);
		this->triangleVertices = (TriangleVertex *)operator new(this->params.count * 6 * sizeof(TriangleVertex));
		memset(this->triangleVertices, 0, this->params.count * 6 * sizeof(TriangleVertex));
		break;
	case 2:
		this->quadVertices = (QuadVertex *)operator new(this->params.count * sizeof(QuadVertex));
		memset(this->quadVertices, 0, this->params.count * sizeof(QuadVertex));
		this->quadCorners = (QuadCorner *)operator new(this->params.count * 4 * sizeof(QuadCorner));
		break;
	}
	this->sortKeys = (float *)operator new(this->params.count * sizeof(float));
	memset(this->sortKeys, 0, this->params.count * sizeof(float));
	this->sortOrder = (int *)operator new(this->params.count * sizeof(int));
	memset(this->sortOrder, 0, this->params.count * sizeof(int));
	this->windFactors = (float *)operator new(this->params.count * sizeof(float));
	memset(this->windFactors, 0, this->params.count * sizeof(float));
	this->coordOffsets = (float *)operator new(this->params.count * sizeof(D3DVECTOR));
	this->baseFrames = (BYTE *)operator new(this->params.count);
	memset(this->baseFrames, 0, this->params.count);
	this->fadeNear = 800.0f * DrawScale();
	this->fadeFar = 1200.0f * DrawScale();
	this->regionHandle = -1;
}

// Address: 0x0005F970
// Status: matching
// The unsigned conversion of startDelayRange is written twice in the expression: the
// original converts it with `fild` straight from the member (a float local for
// it spills the register instead). The two copies at the end are loops (spelled
// out, the stores interleave with the next loads).
// Takes the settings by value and keeps them (except the number of
// particles, which stays), makes the direction a unit vector and draws the
// randomized values: the lifetime from emitDuration (+- half of emitDurationRange)
// and the start value from startDelay (+- half of startDelayRange).
void CParticleSystem::SetParams(ParticleParams params) {
	UINT count = this->params.count;
	this->params = params;
	this->params.count = count;
	vNormalized(&this->params.direction, &this->params.direction);
	this->startPosition = this->params.position;
	if (this->params.emitDuration == -1 || this->params.emitDurationRange == 0) {
		this->emitDuration = this->params.emitDuration;
	} else {
		this->emitDuration = (int)(g_fRng.get() * this->params.emitDurationRange + this->params.emitDuration - (this->params.emitDurationRange >> 1));
		if (this->emitDuration < 1) {
			this->emitDuration = 1;
		}
	}
	if (this->params.startDelayRange != 0) {
		this->startDelay = (int)(g_fRng.get() * (float)(UINT)this->params.startDelayRange + this->params.startDelay - (float)(UINT)this->params.startDelayRange * 0.5f);
		if (this->startDelay < 0) {
			this->startDelay = 0;
		}
	} else {
		this->startDelay = this->params.startDelay;
	}
	for (int i = 0; i < 4; i++) {
		this->rotationSpeed[i] = this->params.rotationSpeed[i];
	}
	for (int i = 0; i < 3; i++) {
		this->directionTurnSpeed[i] = this->params.directionTurnSpeed[i];
	}
}

// Address: 0x0005FAF0
// Status: matching
// Sets the four vertices of quad `quad` for particle `index`: the corners
// of the unit quad with the texture coordinates of the frame of the particle
// (the frame advances with its age when it has a frame length).
void CParticleSystem::SetQuad(int quad, int index) {
	Particle * particle = this->particles[index];
	UINT frameLength = particle->frameLength;
	if (frameLength == 0) {
		frameLength = 1;
	}
	int columns = this->params.frameColumns;
	if (columns == 0) {
		columns = 1;
	}
	int rows = this->params.frameRows;
	if (rows == 0) {
		rows = 1;
	}
	float step = 1.0f / columns;
	BYTE frame;
	if (particle->frameLength == 0) {
		frame = this->baseFrames[index];
	} else {
		frame = particle->age / (int)frameLength + this->baseFrames[index];
		if (this->params.loopFrames != 0) {
			frame = frame % rows;
		} else if (frame >= rows) {
			frame = rows - 1;
		}
	}
	float u = (frame % columns) * step;
	float v = (frame / columns) * step;
	QuadCorner * vertex = this->quadCorners + quad * 4;
	*vertex = g_unitQuad[0];
	vertex->u = u;
	vertex->v = v;
	vertex++;
	*vertex = g_unitQuad[1];
	vertex->u = step + u;
	vertex->v = v;
	vertex++;
	*vertex = g_unitQuad[2];
	vertex->u = u;
	vertex->v = v + step;
	vertex++;
	*vertex = g_unitQuad[3];
	vertex->u = step + u;
	vertex->v = v + step;
}

// Address: 0x0005FC40
// Status: matching
// The same for the six vertices (two triangles) of quad `quad` of the
// kind 1 buffer; only the texture coordinates are set.
void CParticleSystem::SetTriangles(int quad, int index) {
	Particle * particle = this->particles[index];
	UINT frameLength = particle->frameLength;
	if (frameLength == 0) {
		frameLength = 1;
	}
	int columns = this->params.frameColumns;
	if (columns == 0) {
		columns = 1;
	}
	int rows = this->params.frameRows;
	if (rows == 0) {
		rows = 1;
	}
	float step = 1.0f / columns;
	BYTE frame;
	if (particle->frameLength == 0) {
		frame = this->baseFrames[index];
	} else {
		frame = particle->age / (int)frameLength + this->baseFrames[index];
		if (this->params.loopFrames != 0) {
			frame = frame % rows;
		} else if (frame >= rows) {
			frame = rows - 1;
		}
	}
	float u = (frame % columns) * step;
	float v = (frame / columns) * step;
	TriangleVertex * vertex = this->triangleVertices + quad * 6;
	vertex->u = u;
	vertex->v = step + v;
	vertex++;
	vertex->u = u;
	vertex->v = v;
	vertex++;
	vertex->u = u + step;
	vertex->v = v;
	vertex++;
	vertex->u = u;
	vertex->v = step + v;
	vertex++;
	vertex->u = u + step;
	vertex->v = v;
	vertex++;
	vertex->u = u + step;
	vertex->v = step + v;
}

// Address: 0x0005FD70
// Status: matching
// Starts the system (state 2) unless it already has a state, then calls its
// slot 1.
void CParticleSystem::Exec0Event() {
	if (this->state == 0) {
		this->state = 2;
	}
	this->Exec0Default();
}

// Address: 0x0005FD90
// Status: matching
// Calls slot 1 when the kind of the system (an entry of g_effectKinds) has the
// flag 8.
void CParticleSystem::Exec0FreezeCam() {
	if (g_effectKinds[this->effectKind].flags & 8) {
		this->Exec0Default();
	}
}

// Address: 0x0005FDB0
// Status: matching
// Returns by value (hidden result pointer first). A vector perpendicular to (a, b, c) in the plane of two of its non-zero
// components, normalized.
D3DVECTOR CParticleSystem::Perpendicular(D3DVECTOR v) {
	D3DVECTOR result;
	result.x = 0.0f;
	result.y = 0.0f;
	result.z = 0.0f;
	if (v.y != 0.0f) {
		result.x = 1.0f;
		result.y = v.x / v.y * -1.0f;
		result.z = 0.0f;
	} else if (v.z != 0.0f) {
		result.y = 0.0f;
		result.x = 1.0f;
		result.z = v.x / v.z * -1.0f;
	} else if (v.x != 0.0f) {
		result.y = 1.0f;
		result.x = v.y / v.x * (result.z * -1.0f); // result.z is still 0 here: a product with -0.0
		result.z = 0.0f;
	}
	vNormalized(&result, &result);
	return result;
}

// Address: 0x0005FE80
// Status: matching
// Distance of the system from the camera in the xz plane (the point
// position through the matrix at 0x94): 0 outside fadeFar, 1 inside
// fadeNear, and a fade between; counts the frames inside.
int CParticleSystem::CameraDistance() {
	float position[3];
	PushMatrix();
	LoadMatrix(this->cameraMatrix);
	TransformVertex(position, &this->params.position.x);
	PopMatrix();
	float distance = FSqrt(position[0] * position[0] + position[2] * position[2]);
	if (distance > this->fadeFar) {
		this->distanceFade = 0.0f;
		return 0;
	}
	this->drawnSinceUpdate++;
	if (distance <= this->fadeNear) {
		this->distanceFade = 1.0f;
		return 1;
	}
	this->distanceFade = 1.0f - (distance - this->fadeNear) / (this->fadeFar - this->fadeNear);
	return 1;
}

// Address: 0x0005FF50
// Status: matching
void CParticleSystem::SetMeshLight() {
	if (this->mesh) {
		D3DVECTOR direction;
		PushMatrix();
		LoadMatrix(this->cameraMatrix);
		GetTranslate(&direction.x);
		LoadMatrix(this->inverseRotation);
		TransformNormal(&direction.x, &direction.x);
		vProd(&direction, &direction, -1.0f);
		PopMatrix();
		this->mesh->stage1Key = TextureKeyForKind(g_effectKinds[this->effectKind].kind);
		this->regionHandle = g_stageRegions.FindRegion(&direction, this->regionHandle);
		this->mesh->stage1AlphaOffset = g_stageRegions.GetRegionValue(&direction, this->regionHandle);
	}
}

// Address: 0x00060010
// Status: matching
// The six vertices of a quad drawn with its four corner offsets (scaled)
// around a center: two triangles.
void CParticleSystem::MakeQuad(TriangleVertex * out, D3DVECTOR * center, D3DVECTOR * corners, float scale, float unused, DWORD colour) {
	TriangleVertex * vertex = out;
	vertex->x = scale * corners[2].x + center->x;
	vertex->y = scale * corners[2].y + center->y;
	vertex->z = scale * corners[2].z + center->z;
	vertex->colour = colour;
	vertex->u = 0.0f;
	vertex->v = 1.0f;
	vertex++;
	vertex->x = scale * corners[0].x + center->x;
	vertex->y = scale * corners[0].y + center->y;
	vertex->z = scale * corners[0].z + center->z;
	vertex->colour = colour;
	vertex->u = 0.0f;
	vertex->v = 0.0f;
	vertex++;
	vertex->x = scale * corners[1].x + center->x;
	vertex->y = scale * corners[1].y + center->y;
	vertex->z = scale * corners[1].z + center->z;
	vertex->colour = colour;
	vertex->u = 1.0f;
	vertex->v = 0.0f;
	vertex++;
	*vertex = vertex[-3];
	vertex++;
	*vertex = vertex[-2];
	vertex++;
	vertex->x = scale * corners[3].x + center->x;
	vertex->y = scale * corners[3].y + center->y;
	vertex->z = scale * corners[3].z + center->z;
	vertex->colour = colour;
	vertex->u = 1.0f;
	vertex->v = 1.0f;
}

// Address: 0x00060120
// Status: matching
// The same around a center with the half axes at +0x18 and +0x24 of the
// second argument.
void CParticleSystem::MakeQuadFromAxes(TriangleVertex * out, D3DVECTOR * center, D3DVECTOR * axes, DWORD colour) {
	TriangleVertex * vertex = out;
	vertex->x = center->x + axes[2].x;
	vertex->y = axes[2].y + center->y;
	vertex->z = center->z + axes[2].z;
	vertex->colour = colour;
	vertex->u = 0.0f;
	vertex->v = 1.0f;
	vertex++;
	vertex->x = center->x - axes[3].x;
	vertex->y = center->y - axes[3].y;
	vertex->z = center->z - axes[3].z;
	vertex->colour = colour;
	vertex->u = 0.0f;
	vertex->v = 0.0f;
	vertex++;
	vertex->x = center->x - axes[2].x;
	vertex->y = center->y - axes[2].y;
	vertex->z = center->z - axes[2].z;
	vertex->colour = colour;
	vertex->u = 1.0f;
	vertex->v = 0.0f;
	vertex++;
	*vertex = vertex[-3];
	vertex++;
	*vertex = vertex[-2];
	vertex++;
	vertex->x = center->x + axes[3].x;
	vertex->y = axes[3].y + center->y;
	vertex->z = axes[3].z + center->z;
	vertex->colour = colour;
	vertex->u = 1.0f;
	vertex->v = 1.0f;
}

// Address: 0x00060200
// Status: matching
// Calls slot 3 unless the system is stopped (state 1).
void CParticleSystem::DrawListEvent(unsigned phase) {
	if (this->state != 1) {
		this->DrawListDefault(phase);
	}
}

// Address: 0x00060220
// Status: matching
// Returns by value (the caller passes the address of the result first). A
// quaternion (w, x, y, z) from an axis and an angle in degrees: the half
// angle in 16-bit units, normalized.
Quat CParticleSystem::AxisAngle(D3DVECTOR axis, float angle) {
	Quat q;
	float halfAngle = angle * 0.5f;
	int half = (int)(halfAngle * 182.04445f);
	q.w = Cos(half);
	q.x = Sin(half) * axis.x;
	q.y = Sin(half) * axis.y;
	q.z = Sin(half) * axis.z;
	float scale = 1.0f / FSqrt(q.z * q.z + q.y * q.y + q.x * q.x + q.w * q.w);
	q.w = q.w * scale;
	q.x = q.x * scale;
	q.y = q.y * scale;
	q.z = scale * q.z;
	return q;
}

// Address: 0x00060300
// Status: matching
// Indexed entries in plain for loops: a walking float pointer turns the copy
// into *out into integer moves, and do/while loops swap the counter and the
// entry pointer between esi and edx.
// Looks for an entry of the table (id, value) with the id `axis` whose
// value lies in one of the two ranges [lo - radiusLo, hi - radiusHi]
// (returns -1) and [hi + radiusHi, lo + radiusLo] (returns 1), and stores the
// value in *out (relative to the center when localSpace is 1).
int CParticleSystem::FindEntryInRange(int axis, float lo, float hi, float * out, float radiusLo, float radiusHi) {
	int i;
	if (this->params.localSpace == 1) {
		lo = lo + (&this->params.position.x)[axis];
		hi = hi + (&this->params.position.x)[axis];
		for (i = 0; i < this->wallCount; i++) {
			if (axis == this->walls[i].id) {
				*out = this->walls[i].value;
				if (lo - radiusLo <= *out && *out <= hi - radiusHi) {
					*out = *out - (&this->params.position.x)[axis];
					return -1;
				}
				if (hi + radiusHi <= *out && *out <= lo + radiusLo) {
					*out = *out - (&this->params.position.x)[axis];
					return 1;
				}
			}
		}
	} else {
		for (i = 0; i < this->wallCount; i++) {
			if (axis == this->walls[i].id) {
				*out = this->walls[i].value;
				if (lo - radiusLo <= *out && *out <= hi - radiusHi) {
					return -1;
				}
				if (hi + radiusHi <= *out && *out <= lo + radiusLo) {
					return 1;
				}
			}
		}
	}
	return 0;
}

// Address: 0x00060470
// Status: matching
// Every compare is written key first (`key > pivot`, not `pivot < key`), which
// is what loads the key first; the outer loop ends with `if (high <= j + 1)
// return;` (a do/while on low reverses the last compare).
// Quicksort of the keys sortKeys (ascending, descending when descending is not
// 0) with the particle numbers sortOrder following them.
void CParticleSystem::Sort(int descending, int low, int high) {
	for (;;) {
		float pivot = (this->sortKeys[low] + this->sortKeys[high]) * 0.5f;
		int i = low;
		int j = high;
		if (low < high) {
			do {
				if (descending == 0) {
					while (this->sortKeys[i] < pivot) {
						i++;
					}
					while (this->sortKeys[j] > pivot) {
						j--;
					}
				} else {
					while (this->sortKeys[i] > pivot) {
						i++;
					}
					while (this->sortKeys[j] < pivot) {
						j--;
					}
				}
				if (i >= j) {
					break;
				}
				float key = this->sortKeys[i];
				int number = this->sortOrder[i];
				this->sortKeys[i] = this->sortKeys[j];
				this->sortOrder[i] = this->sortOrder[j];
				this->sortKeys[j] = key;
				this->sortOrder[j] = number;
				i++;
				j--;
				if (i == j) {
					j++;
				}
			} while (i < j);
		}
		if (low < i - 1) {
			Sort(descending, low, i - 1);
		}
		if (high <= j + 1) {
			return;
		}
		low = j + 1;
	}
}


// The effects //////////////////////////////////////////////////////////////////

// Address: 0x000605B0
// Status: matching
// Makes the COM object that all effects share (g_texIndex + 0x24) the first time.
CEffectManager::CEffectManager(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, int unused) : CActBase(lpParent, ActID, ActFlag) {
	g_lpActMan->GetAction(eACTID_MISSION);
	if (g_effectQuads == NULL) {
		g_drawFactory->CreateQuadBuffer(3000, 3000, 0x100, &g_effectQuads);
	}
	this->waitingForFile = 1;
}

// Address: 0x00060650
// Status: matching
CEffectManager::~CEffectManager() {
	if (g_effectQuads) {
		while (g_effectQuads->Release()) {}
		g_effectQuads = NULL;
	}
}

// Slot 4: not in this object's code; folded into the identical body at
// 0x000AECC0 (CActBase::callExec0Default)
inline void CEffectManager::Exec0Event() {
	this->Exec0Default();
}

// The system with the handle among the children, or NULL
static inline CParticleSystem * findSystem(CEffectManager * manager, int handle) {
	for (CParticleSystem * system = (CParticleSystem *)manager->m_lpChild; system; system = (CParticleSystem *)system->m_lpSiblingNext) {
		if (system->handle == handle) {
			return system;
		}
	}
	return NULL;
}

// Address: 0x000606C0
// Status: matching
// Sets the direction of the system and of every system linked after it.
void CEffectManager::SetDirection(int handle, D3DVECTOR * direction) {
	do {
		CParticleSystem * system = findSystem(this, handle);
		if (!system) {
			return;
		}
		system->params.position.x = direction->x;
		system->params.position.y = direction->y;
		system->params.position.z = direction->z;
		int next = system->linkedHandle;
		if (!next || !findSystem(this, next)) {
			return;
		}
		handle = next;
	} while (true);
}

// Address: 0x00060730
// Status: matching
// The same for the second vector, which it normalizes first.
void CEffectManager::SetNormal(int handle, D3DVECTOR * direction) {
	do {
		CParticleSystem * system = findSystem(this, handle);
		if (!system) {
			return;
		}
		vNormalized(direction, direction);
		system->params.direction.x = direction->x;
		system->params.direction.y = direction->y;
		system->params.direction.z = direction->z;
		int next = system->linkedHandle;
		if (!next || !findSystem(this, next)) {
			return;
		}
		handle = next;
	} while (true);
}

// Address: 0x000607B0
// Status: matching
void CEffectManager::StopEmission(int handle) {
	do {
		CParticleSystem * system = findSystem(this, handle);
		if (!system) {
			return;
		}
		system->emitDuration = 0;
		int next = system->linkedHandle;
		if (!next || !findSystem(this, next)) {
			return;
		}
		handle = next;
	} while (true);
}

// Address: 0x00060810
// Status: matching
// Deletes the system with the handle and, first, the system it is linked to.
void CEffectManager::DeleteEffect(int handle) {
	CParticleSystem * system = findSystem(this, handle);
	if (system) {
		int linked = system->linkedHandle;
		if (linked && findSystem(this, linked)) {
			DeleteEffect(linked);
		}
		system->SetDelete(system);
		system->SetDeleteChild(system->m_lpChild);
	}
}

// Address: 0x00060870
// Status: matching
// Deletes every system of the group (effectKind).
void CEffectManager::DeleteGroup(int group) {
	CParticleSystem * system = (CParticleSystem *)m_lpChild;
	while (system) {
		CParticleSystem * next = (CParticleSystem *)system->m_lpSiblingNext;
		if (system->effectKind == group) {
			DeleteEffect(system->handle);
		}
		system = next;
	}
}

// Address: 0x000608B0
// Status: matching
// Deletes all systems.
void CEffectManager::DeleteChildren() {
	for (CParticleSystem * system = (CParticleSystem *)m_lpChild; system; system = (CParticleSystem *)system->m_lpSiblingNext) {
		int handle = system->handle;
		CParticleSystem * found = findSystem(this, handle);
		if (found) {
			int linked = found->linkedHandle;
			if (linked && findSystem(this, linked)) {
				DeleteEffect(linked);
			}
			found->SetDelete(found);
			found->SetDeleteChild(found->m_lpChild);
		}
	}
}

// Address: 0x00060930
// Status: matching
void CEffectManager::RestartEffect(int handle, int stopped) {
	do {
		CParticleSystem * system = findSystem(this, handle);
		if (!system) {
			return;
		}
		system->emissionStopped = stopped;
		system->emitElapsed = 0;
		int next = system->linkedHandle;
		if (!next || !findSystem(this, next)) {
			return;
		}
		handle = next;
	} while (true);
}

// Address: 0x000609A0
// Status: matching
// Whether the effect is over: no system has the handle any more.
int CEffectManager::IsOver(int handle) {
	int over;
	if (findSystem(this, handle)) {
		over = 0;
	} else {
		over = 1;
	}
	g_effectOver = over;
	return over;
}

// Address: 0x000609E0
// Status: matching
void CEffectManager::SetBlend(int handle, float factor) {
	do {
		CParticleSystem * system = findSystem(this, handle);
		if (!system) {
			return;
		}
		system->settingsBlend = factor;
		int next = system->linkedHandle;
		if (!next || !findSystem(this, next)) {
			return;
		}
		handle = next;
	} while (true);
}

// Address: 0x00060A40
// Status: matching
// One result and one return: returns from the cases move the result to ecx and
// the count load ahead of the division.
// The size of the system the settings make: the object, a part per particle
// (0xB5 bytes), 12 bytes per entry of trailLength and the arrays of the way the
// quads are drawn. The count of particles is capped like in the constructor.
int CEffectManager::SystemSize(ParticleParams * settings) {
	int n = (settings->trailLength + 1) * settings->life * settings->emitRate;
	n = n / 60 + 1;
	if ((int)settings->count < n) {
		n = settings->count;
	}
	int size = n * (sizeof(Particle *) + sizeof(Particle) + 2 * sizeof(D3DVECTOR) + 3 * sizeof(float) + sizeof(int) + sizeof(BYTE)) + sizeof(CParticleSystem) + settings->trailLength * sizeof(D3DVECTOR);
	switch (settings->kind) {
	case 0:
		size += n * sizeof(PointVertex);
		break;
	case 1:
		size += n * sizeof(TriangleVertex);
		break;
	case 2:
		size += n * (sizeof(QuadVertex) + 4 * sizeof(QuadCorner));
		break;
	}
	return size;
}

// Address: 0x00060AC0
// Status: matching
// Waits for the effect file: finds the first of the six that is loaded.
void CEffectManager::Exec0Default() {
	g_lpActMan->GetAction(eACTID_MISSION);
	if (this->waitingForFile) {
		UINT id;
		for (id = 0; id <= 5; id++) {
			if (FileCheck(eFILETYPE_EFFECT, id)) {
				break;
			}
		}
		if (id <= 5) {
			this->effectFile = id;
			this->waitingForFile = 0;
		}
	}
}

// Address: 0x00060B10
// Status: matching
void __cdecl SetEffectDirection(int handle, D3DVECTOR * direction) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects) {
		effects->SetDirection(handle, direction);
	}
}

// Slot 10 of CEffectManager: not in this object's code; folded into the
// identical body at 0x000AECC0, as slot 4 is
inline void CEffectManager::Exec0FreezeCam() {
	this->Exec0Default();
}

// Address: 0x00060B40
// Status: matching
void __cdecl SetEffectNormal(int handle, D3DVECTOR * direction) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects) {
		effects->SetNormal(handle, direction);
	}
}

// Address: 0x00060B70
// Status: matching
void __cdecl StopEffectEmission(int handle) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects) {
		effects->StopEmission(handle);
	}
}

// Address: 0x00060BA0
// Status: matching
void __cdecl EndEffect(int handle) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects) {
		effects->DeleteEffect(handle);
	}
}

// Address: 0x00060BD0
// Status: matching
// The original passes the vector in eax: the compiler gives a static function
// that convention only when it sees the callers (DrawKind3) in the same unit.
// The yaw of a direction in 16-bit angle units: the angle to (0, 0, -1) of its
// horizontal part, from the other side when x is positive. The vector copy
// is a block copy declared after the forward vector.
static int DirectionYaw(D3DVECTOR * direction) {
	D3DVECTOR forward;
	forward.x = 0.0f;
	forward.y = 0.0f;
	forward.z = -1.0f;
	D3DVECTOR flat = *direction;
	flat.y = 0.0f;
	vNormalized(&flat, &flat);
	float dot = vDot(&flat, &forward);
	int angle = ASin(dot);
	if (flat.x > 0.0f) {
		return 0x10000 - angle;
	}
	return angle;
}

// Address: 0x00060C60
// Status: matching
void __cdecl EndEffectGroup(int group) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects) {
		effects->DeleteGroup(group);
	}
}

// Address: 0x00060C90
// Status: matching
void __cdecl EndAllEffects() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects) {
		effects->DeleteChildren();
	}
}

// Address: 0x00062010
// Status: matching
// CEffectManager::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00062030
// Status: matching
// The original has one `operator new` followed by a branch on `parent` into
// two constructor calls (exception states 0 and 1, two unwind entries): two
// `new` expressions in an if/else, whose shared allocation VC7 hoists only
// once the recursive call is also written out as four calls (the original's
// branches around the pushes are those calls tail-merged); with the ternaries
// in the arguments there is one constructor call and one state. The kind 6
// flag is bit 0x80 of getMissionFlags5Inverted (test al, al; js).
// Makes a system of quads of the given kind (an entry of g_effectKinds) from the
// settings (and the settings it ends with), as a child of `parent` (this when
// none), and returns its number, or -1 when the kind 6 effect is not available or the
// systems would use more than 0x200000 bytes. The kind 7 is made as 9. A
// system the settings link to (the next member of the chain) is made too and
// numbered in linkedHandle. Flags of the kind: bit 0 and bit 1 set the fields
// agesOutOfView and culledBySphere (AgeParticles counts ages when agesOutOfView is set).
int CEffectManager::MakeQuadSystem(int kind, CActBase * parent, ParticleParams * settings, ParticleParams * endSettings, D3DVECTOR * position, D3DVECTOR * normal) {
	if (kind == 6) {
		if ((getMissionFlags5Inverted() & 0x80) == 0) {
			return -1;
		}
	} else if (kind == 7) {
		kind = 9;
	}
	int size = SystemSize(settings);
	if ((UINT)(s_systemsSize + size) > 0x200000) {
		return -1;
	}
	CParticleSystem * system;
	if (parent) {
		system = new CParticleSystem(parent, (eACTID)-1, (eACTFLAG)0x1000, settings, endSettings, size);
	} else {
		system = new CParticleSystem(this, (eACTID)-1, (eACTFLAG)0x1000, settings, endSettings, size);
	}
	system->effectKind = kind;
	if (position) {
		system->params.position.x = position->x;
		system->params.position.y = position->y;
		system->params.position.z = position->z;
	}
	if (normal) {
		system->params.direction.x = normal->x;
		system->params.direction.y = normal->y;
		system->params.direction.z = normal->z;
		vNormalized(&system->params.direction, &system->params.direction);
	}
	system->radius = g_effectKinds[kind].radius;
	if (g_effectKinds[kind].flags & 1) {
		system->agesOutOfView = 1;
	}
	if (g_effectKinds[kind].flags & 2) {
		system->culledBySphere = 1;
	}
	if (settings->next) {
		if (parent) {
			if (endSettings == NULL) {
				system->linkedHandle = MakeQuadSystem(kind, parent, settings->next, NULL, position, normal);
			} else {
				system->linkedHandle = MakeQuadSystem(kind, parent, settings->next, endSettings->next, position, normal);
			}
		} else {
			if (endSettings == NULL) {
				system->linkedHandle = MakeQuadSystem(kind, this, settings->next, NULL, position, normal);
			} else {
				system->linkedHandle = MakeQuadSystem(kind, this, settings->next, endSettings->next, position, normal);
			}
		}
	}
	return system->handle;
}

// Address: 0x00062230
// Status: matching
// The same for the kind 0x84 and without a parent, an end or a size check.
int CEffectManager::MakeQuadSystemKind84(ParticleParams * settings, D3DVECTOR * position, D3DVECTOR * normal) {
	int size = SystemSize(settings);
	CParticleSystem * system = new CParticleSystem(this, (eACTID)-1, (eACTFLAG)0x1000, settings, NULL, size);
	system->effectKind = 0x84;
	if (position) {
		system->params.position.x = position->x;
		system->params.position.y = position->y;
		system->params.position.z = position->z;
	}
	if (normal) {
		D3DVECTOR * out = &system->params.direction;
		out->x = normal->x;
		system->params.direction.y = normal->y;
		system->params.direction.z = normal->z;
		vNormalized(out, out);
	}
	system->radius = g_effectKinds[0x84].radius;
	if (g_effectKinds[0x84].flags & 1) {
		system->agesOutOfView = 1;
	}
	if (g_effectKinds[0x84].flags & 2) {
		system->culledBySphere = 1;
	}
	if (settings->next) {
		system->linkedHandle = MakeQuadSystemKind84(settings->next, position, normal);
	}
	return system->handle;
}

// Address: 0x00062360
// Status: matching
// Makes the effect of the kind 0x84 from outside (the action 0xE8 is found first);
// returns the number of its system, 0 when there is no action.
int __cdecl MakeQuadSystemKind84FromAction(ParticleParams * settings, D3DVECTOR * position, D3DVECTOR * normal) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (!effects) {
		return 0;
	}
	return effects->MakeQuadSystemKind84(settings, position, normal);
}

// Address: 0x00062390
// Status: matching
// Frees the particles, their arrays and the buffer, and takes the size of the
// system off the total (s_systemsSize).
CParticleSystem::~CParticleSystem() {
	for (int i = 0; i < (int)this->params.count; i++) {
		Particle * particle = this->particles[i];
		if (particle) {
			freeParticle(particle);
		}
	}
	if (this->particles) {
		delete this->particles;
	}
	if (this->previousPositions) {
		delete this->previousPositions;
	}
	if (this->previousRadii) {
		delete this->previousRadii;
	}
	if (this->points) {
		delete this->points;
	}
	if (this->quadVertices) {
		delete this->quadVertices;
	}
	if (this->quadCorners) {
		delete this->quadCorners;
	}
	if (this->triangleVertices) {
		delete this->triangleVertices;
	}
	if (this->sortKeys) {
		delete this->sortKeys;
	}
	if (this->sortOrder) {
		delete this->sortOrder;
	}
	if (this->windFactors) {
		delete this->windFactors;
	}
	if (this->coordOffsets) {
		delete this->coordOffsets;
	}
	if (this->baseFrames) {
		delete this->baseFrames;
	}
	if (this->vertexBuffer) {
		while (this->vertexBuffer->Release()) {}
	}
	s_systemsSize -= this->memorySize;
}

// Address: 0x00062520
// Status: matching
// Two vDist calls, one per branch, let VC7 hoist the shared `lea ecx` of the
// position above the test (one call with a selected pointer loads it last).
// vNormalized is written at the end of each of the three branches: VC7 merges
// the copies into the original's single call (`lea ecx` before `lea edx`), and
// only this form puts velocity below q in the frame. Notes that held: a local
// assigned after its declaration (`D3DVECTOR perpendicular; perpendicular =
// Perpendicular(...)`, `Quat q; q = ...`) keeps the original's copies
// where an initialized one drops them; `for (i < 3)` with a call in the body
// unrolls, a do/while does not; casts of a member are repeated rather than
// kept in a local (one fild of the member).
// Makes the next particle: finds the first free slot (returns -1 when there is
// none), turns the direction of the settings by the angles of directionTurn,
// takes a random position (RandomPerpendicular) and a random velocity direction (a
// vector perpendicular to the direction turned by an angle that depends on the
// distance, or randomly, then turned about the direction), and gives the
// particle its random size, life, trail, frame and the rest of its settings,
// each as the value plus or minus half of its range.
int CParticleSystem::EmitParticle() {
	int index = 0;
	D3DVECTOR origin;
	origin.x = 0.0f;
	origin.y = 0.0f;
	origin.z = 0.0f;
	D3DVECTOR position;
	position.x = 0.0f;
	position.y = 0.0f;
	position.z = 0.0f;
	for (index = 0; index < this->params.count; index++) {
		if (this->particles[index] == NULL) {
			break;
		}
	}
	if (index >= this->params.count) {
		return -1;
	}
	D3DVECTOR direction = this->params.direction;
	PushIdentityMatrix();
	int angles[3];
	int i = 0;
	do {
		angles[i] = (int)(this->directionTurn[i] * 182.04445f);
		i++;
	} while (i <= 2);
	RotateCoord(angles, 0);
	TransformNormal(&direction.x, &direction.x);
	PopMatrix();
	position = RandomPerpendicular(direction);
	this->previousPositions[index] = position;
	D3DVECTOR velocity;
	if (this->params.radialSpawn_MAYBE == 0) {
		D3DVECTOR perpendicular;
		perpendicular = Perpendicular(direction);
		Quat q;
		float angle;
		if (this->params.spreadByDistance == 0) {
			angle = g_fRng.get() * this->params.spread * 0.5f;
		} else {
			float dist;
			if (this->params.localSpace == 0) {
				dist = vDist(&position, &this->params.position);
			} else {
				dist = vDist(&position, &origin);
			}
			angle = (this->params.spread * 0.5f) * (dist / this->params.spawnRadius);
		}
		q = AxisAngle(perpendicular, angle);
		PushIdentityMatrix();
		Quaternion((MGLQUATERNION *)&q);
		D3DVECTOR turned;
		TransformNormal(&turned.x, &direction.x);
		PopMatrix();
		if (this->params.spreadByDistance == 0) {
			q = AxisAngle(direction, g_fRng.get() * 360.0f);
		} else {
			q = AxisAngle(direction, this->spawnAngle + 90.0f);
		}
		PushIdentityMatrix();
		Quaternion((MGLQUATERNION *)&q);
		TransformNormal(&velocity.x, &turned.x);
		PopMatrix();
		vNormalized(&velocity, &velocity);
	} else if (this->params.localSpace == 0) {
		vDiff(&velocity, &position, &this->params.position);
		vNormalized(&velocity, &velocity);
	} else {
		velocity = position;
		vNormalized(&velocity, &velocity);
	}
	this->previousRadii[index] = this->params.sizeScale * this->params.sizes[0] * 0.5f;
	for (int i = 0; i < 3; i++) {
		if (this->params.offsetRange[i] != 0.0f) {
			this->coordOffsets[index * 3 + i] = g_fRng.get() * this->params.offsetRange[i] - this->params.offsetRange[i] * 0.5f;
		} else {
			this->coordOffsets[index * 3 + i] = 0.0f;
		}
	}
	if (this->params.uniformOffset) {
		this->coordOffsets[index * 3 + 1] = this->coordOffsets[index * 3];
		this->coordOffsets[index * 3 + 2] = this->coordOffsets[index * 3];
	}
	this->particles[index] = new Particle(position, velocity, g_fRng.get() * this->params.speedRange + this->params.speed - this->params.speedRange * 0.5f);
	this->particles[index]->accel = g_fRng.get() * this->params.accelRange + this->params.accel - this->params.accelRange * 0.5f;
	if (this->params.trailLengthRange != 0) {
		this->particles[index]->trailLength = (int)(g_fRng.get() * (float)this->params.trailLengthRange + (float)this->params.trailLength - (float)this->params.trailLengthRange * 0.5f);
		if (this->particles[index]->trailLength < 0) {
			this->particles[index]->trailLength = 0;
		}
	} else {
		this->particles[index]->trailLength = this->params.trailLength;
	}
	if (this->params.trailScaleRange != 0.0f) {
		this->particles[index]->trailScale = g_fRng.get() * this->params.trailScaleRange + this->params.trailScale - this->params.trailScaleRange * 0.5f;
		if (this->particles[index]->trailScale < 0.0f) {
			this->particles[index]->trailScale = 0.0f;
		}
	} else {
		this->particles[index]->trailScale = this->params.trailScale;
	}
	if (this->params.frameLengthRange != 0) {
		this->particles[index]->frameLength = (int)(g_fRng.get() * (float)this->params.frameLengthRange + (float)this->params.frameLength - (float)this->params.frameLengthRange * 0.5f);
	} else {
		this->particles[index]->frameLength = (USHORT)this->params.frameLength;
	}
	if (this->params.followEmitter_MAYBE > 0.0f) {
		this->particles[index]->velocity.x = this->params.position.x - this->startPosition.x + this->particles[index]->velocity.x;
		this->particles[index]->velocity.y = this->params.position.y - this->startPosition.y + this->particles[index]->velocity.y;
		this->particles[index]->velocity.z = this->params.position.z - this->startPosition.z + this->particles[index]->velocity.z;
	}
	if (this->params.lifeRange != 0) {
		this->particles[index]->life = (int)(g_fRng.get() * (float)this->params.lifeRange + (float)this->params.life - (float)(this->params.lifeRange >> 1));
		if (this->particles[index]->life < 1) {
			this->particles[index]->life = 1;
		}
	} else {
		this->particles[index]->life = this->params.life;
	}
	if (this->particles[index]->trailLength > 0) {
		this->particles[index]->trail = (D3DVECTOR *)operator new(this->particles[index]->trailLength * sizeof(D3DVECTOR));
		for (int i = 0; i < this->particles[index]->trailLength; i++) {
			this->particles[index]->trail[i] = position;
		}
	}
	this->aliveCount++;
	if (this->params.kind == 2 || this->params.kind == 1) {
		if (this->params.randomFrame != 0) {
			USHORT rows = (USHORT)this->params.frameRows;
			g_particleRandom = (USHORT)(int)(g_fRng.get() * (float)rows);
			if (g_particleRandom >= rows) {
				g_particleRandom = rows - 1;
			}
			this->baseFrames[index] = (BYTE)g_particleRandom;
		} else {
			this->baseFrames[index] = 0;
		}
	}
	for (int i = 0; i <= 2; i++) {
		if (this->params.randomAngle != 0) {
			g_particleRandom = (USHORT)(int)(g_fRng.get() * 360.0f);
			if (g_particleRandom >= 0x168) {
				g_particleRandom = 0x167;
			}
			this->particles[index]->angles[i] = (float)g_particleRandom;
		} else {
			this->particles[index]->angles[i] = 0.0f;
		}
	}
	for (int i = 0; i < 3; i++) {
		if (this->params.baseAnglesRange[i] != 0.0f) {
			this->particles[index]->baseAngles[i] = g_fRng.get() * this->params.baseAnglesRange[i] + this->params.baseAngles[i] - this->params.baseAnglesRange[i] * 0.5f;
		} else {
			this->particles[index]->baseAngles[i] = this->params.baseAngles[i];
		}
	}
	for (int i = 0; i < 3; i++) {
		if (this->params.spinRange) {
			this->particles[index]->spin[i] = g_fRng.get() * this->params.spinRange[i] + this->params.spin[i] - this->params.spinRange[i] * 0.5f;
		} else {
			this->particles[index]->spin[i] = this->params.spin[i];
		}
	}
	for (int i = 0; i < 3; i++) {
		if (this->params.spinAccelRange) {
			this->particles[index]->spinAccel[i] = g_fRng.get() * this->params.spinAccelRange[i] + this->params.spinAccel[i] - this->params.spinAccelRange[i] * 0.5f;
		} else {
			this->particles[index]->spinAccel[i] = this->params.spinAccel[i];
		}
	}
	if (this->params.windFactorRange != 0.0f) {
		this->windFactors[index] = g_fRng.get() * this->params.windFactorRange + this->params.windFactor - this->params.windFactorRange * 0.5f;
	} else {
		this->windFactors[index] = this->params.windFactor;
	}
	return index;
}

// Address: 0x00062F50
// Status: matching
// The wall blocks read this->previousPositions[i] and this->previousRadii[i] directly:
// a pointer local (`float * low = &this->previousRadii[i]`) makes VC7 form i * 4
// as a common subexpression, and every index of the loop becomes `shl` plus
// [base + reg] instead of [base + i*4]; a float local for the previous z
// pushes it with fld/fstp. With those gone, the x87 operand order of the
// drift loops, the size and the wind sums follows VC7's numbering of the
// whole body, not the source order: the parentheses around the size product
// and around the x and y partial sums are what put every pair in the
// original's order (the z sum, the drift loops and the angle loop are right
// without them; parentheses on z, or the speed pointer in the second drift
// loop, flip another pair). `direction` stays at function scope (the frame of 0x2C);
// `gap > -0.01f` and `bounce > -1.0f` (written `-0.01f < gap` VC7 swaps the
// compare); the per-second test as `>= 1.0f` with the loop first.
// The two plain loops over directionTurn and rotation must be do/while (a for
// loop is unrolled).
// The update of the system, once the effect files are loaded: advances the
// settings' own drift (directionTurn, rotation and their speeds), and each
// particle (the frame of its animation, its rotation, the drag on its
// velocity, gravity, the trail, the position by the system's wind, bounces off
// the walls of FindEntryInRange on each axis, and its age); frees the ones that
// reached their life, makes new ones (EmitParticle: emitRate per second, once
// per 60 / emitRate frames when that is under one per frame) and deletes the
// system when it has made them all and the last is gone.
void CParticleSystem::Exec0Default() {
	TICK_EVERY(this);
	if (!FileCheck(eFILETYPE_EFFECT, ((CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER))->effectFile)) {
		return;
	}
	if (!FileCheck(eFILETYPE_EFFECT, 6)) {
		return;
	}
	if (this->state == 0) {
		this->state = 1;
	}
	this->mesh = this->params.mesh;
	this->meshFrames = this->params.meshFrames;
	if (this->drawnSinceUpdate == -1) {
		return;
	}
	// The tick that starts a 60 Hz frame does what a frame does once: it sees whether the system was drawn since the
	// frame before (if not it only ages), counts the ages up, frees and makes particles. Every tick moves the particles
	// by its part of a frame (step); the ticks between frames only that, and only for a system the frame's tick ran.
	ParticleTick * tick = tickOf(this);
	float step = g_step;
	if (this->startDelay > 0) {
		if (g_frame) {
			this->startDelay--;
		}
		return;
	}
	if (g_frame) {
		tick->phase = 0.0f;
		tick->running = 0;
		// what the frame before had still to make, had it had all its ticks (the rate changed in play)
		for (; tick->made < tick->batch; tick->made++) {
			EmitParticle();
		}
		tick->batch = 0;
		tick->made = 0;
		if (this->drawnSinceUpdate == 0) {
			AgeParticles();
			return;
		}
		if (this->enabled == 0) {
			return;
		}
		tick->running = 1;
	} else {
		if (!tick->running) {
			return;
		}
		tick->phase += step;
	}
	if (this->blendsSettings) {
		BlendSettings();
	}
	int k = 0;
	do {
		this->directionTurn[k] = this->directionTurn[k] + this->directionTurnSpeed[k] * step;
		this->directionTurnSpeed[k] = this->params.directionTurnAccel[k] * step + this->directionTurnSpeed[k];
		k++;
	} while (k < 3);
	k = 0;
	do {
		this->rotation[k] = this->rotationSpeed[k] * step + this->rotation[k];
		this->rotationSpeed[k] = this->params.rotationAccel[k] * step + this->rotationSpeed[k];
		k++;
	} while (k < 4);
	float gravity = this->params.gravity * (1.0f / 60.0f);
	// the floor's friction is a share of the speed a frame
	float floorFriction = step == 1.0f ? this->params.floorFriction : (float)pow((double)this->params.floorFriction, (double)step);
	D3DVECTOR direction;
	for (int i = 0; i < this->params.count; i++) {
		Particle * p = this->particles[i];
		if (p == NULL) {
			continue;
		}
		if (this->meshFrames) {
			p->frame = p->frame + 0.5f * step;
			if (this->params.loopMeshFrames) {
				if (p->frame >= (float)this->meshFrames->frames) {
					p->frame = 0.0f;
				}
			} else {
				float last = (float)this->meshFrames->frames - 1.0f;
				if (p->frame >= last) {
					p->frame = last;
				}
			}
		}
		int j = 0;
		do {
			float * angle = &p->angles[j];
			*angle = p->spin[j] * step + *angle;
			if (*angle >= 360.0f) {
				*angle = *angle - (float)(int)(*angle * (1.0f / 360.0f)) * 360.0f;
			}
			p->spin[j] = p->spinAccel[j] * step + p->spin[j];
			j++;
		} while (j < 3);
		if (p->velocity.x != 0.0f || p->velocity.y != 0.0f || p->velocity.z != 0.0f) {
			direction = p->velocity;
			vNormalized(&direction, &direction);
			p->velocity.x = direction.x * p->accel * step + p->velocity.x;
			p->velocity.y = direction.y * p->accel * step + p->velocity.y;
			p->velocity.z = direction.z * p->accel * step + p->velocity.z;
			if (direction.x * p->velocity.x < 0.0f || direction.y * p->velocity.y < 0.0f || p->velocity.z * direction.z < 0.0f) {
				p->accel = 0.0f;
				p->velocity.z = 0.0f;
				p->velocity.y = 0.0f;
				p->velocity.x = 0.0f;
			}
		}
		p->velocity.y = p->velocity.y - gravity * step;
		// where the particle was before this tick's move, for the walls (previousPositions is for the draw, below)
		D3DVECTOR before = p->position;
		this->previousRadii[i] = p->radius;
		// the trail takes a point a frame, and its head is the particle
		if (p->trailLength > 0 && g_frame) {
			p->trail[p->trailNext] = p->position;
			p->trailCount++;
			if (p->trailCount > p->trailLength) {
				p->trailCount = (USHORT)p->trailLength;
			}
			p->trailNext++;
			if (p->trailNext >= p->trailLength) {
				p->trailNext = 0;
			}
		}
		float value = ((this->params.kind == 0 ? this->params.sizes[0] : ParticleCoord(i, 0)) * 0.5f) * this->params.sizeScale;
		p->radius = value;
		p->position.y = (this->windFactors[i] * this->params.wind[1] + p->velocity.y) * step + p->position.y;
		p->position.x = (this->windFactors[i] * this->params.wind[0] + p->velocity.x) * step + p->position.x;
		p->position.z = (this->windFactors[i] * this->params.wind[2] + p->velocity.z) * step + p->position.z;
		if (this->params.collide) {
			float margin = value + 0.001f;
			if (this->collideY) {
				float hit;
				int side = FindEntryInRange(1, p->position.y, before.y, &hit, value, this->previousRadii[i]);
				float gap = (before.y - this->previousRadii[i]) - hit;
				if (this->params.floorFriction != 1.0f && gap < 0.01f && gap > -0.01f) {
					p->velocity.x = floorFriction * p->velocity.x;
					p->velocity.z = floorFriction * p->velocity.z;
				}
				if (side == -1) {
					float bounce = -((g_fRng.get() * this->params.bounceRange + this->params.bounce - this->params.bounceRange * 0.5f) * p->velocity.y);
					p->velocity.y = bounce;
					if (bounce < 1.0f && bounce > -1.0f) {
						p->velocity.y = 0.0f;
					}
					p->position.y = hit + margin;
				} else if (side == 1) {
					float bounce = -((g_fRng.get() * this->params.bounceRange + this->params.bounce - this->params.bounceRange * 0.5f) * p->velocity.y);
					p->velocity.y = bounce;
					if (bounce < 1.0f && bounce > -1.0f) {
						p->velocity.y = 0.0f;
					}
					p->position.y = hit - margin;
				}
			}
			if (this->collideX) {
				float hit;
				int side = FindEntryInRange(0, p->position.x, before.x, &hit, value, this->previousRadii[i]);
				if (side == -1) {
					p->velocity.x = p->velocity.x * -1.0f;
					p->position.x = hit + margin;
				} else if (side == 1) {
					p->velocity.x = p->velocity.x * -1.0f;
					p->position.x = hit - margin;
				}
			}
			if (this->collideZ) {
				float hit;
				int side = FindEntryInRange(2, p->position.z, before.z, &hit, value, this->previousRadii[i]);
				if (side == -1) {
					p->velocity.z = p->velocity.z * -1.0f;
					p->position.z = hit + margin;
				} else if (side == 1) {
					p->velocity.z = p->velocity.z * -1.0f;
					p->position.z = hit - margin;
				}
			}
		}
		// The draw makes a streak of the particle's move of a frame (position less previousPositions): between frames
		// that is this tick's move at a frame's length
		if (step == 1.0f) {
			this->previousPositions[i] = before;
		} else {
			this->previousPositions[i].x = p->position.x - (p->position.x - before.x) / step;
			this->previousPositions[i].y = p->position.y - (p->position.y - before.y) / step;
			this->previousPositions[i].z = p->position.z - (p->position.z - before.z) / step;
		}
		if (!g_frame) {
			continue;
		}
		p->age++;
		if (p->life >= 0 && p->age >= p->life) {
			if (p->trail) {
				delete p->trail;
			}
			delete p;
			this->particles[i] = NULL;
			this->aliveCount--;
			if ((g_effectKinds[this->effectKind].flags & 4) && this->aliveCount <= 0 && this->emitDuration >= 0 && this->emitElapsed >= this->emitDuration) {
				this->SetDelete(this);
				this->SetDeleteChild(this->m_lpChild);
				return;
			}
		}
	}
	if (!g_frame) {
		// the frame's particles still to make: by this tick, its share of them
		int due = (int)ceil((double)((float)tick->batch * (tick->phase + step)) - 0.001);
		if (due > tick->batch) {
			due = tick->batch;
		}
		for (; tick->made < due; tick->made++) {
			EmitParticle();
		}
		return;
	}
	int perSecond = this->params.emitRate;
	if (perSecond > 0 && this->emissionStopped == 0 && (this->emitDuration < 0 || this->emitElapsed < this->emitDuration)) {
		if ((float)perSecond * (1.0f / 60.0f) >= 1.0f) {
			int count = (int)((float)perSecond * (1.0f / 60.0f));
			if (step != 1.0f && this->emitDuration != 1) {
				// A stream: the frame's particles come over its ticks, the first share now (at least one, so a system
				// that ends when it has none left does not end here). A system that makes all its particles in one
				// frame makes them at once, as at 60 Hz: a burst stays one ring.
				tick->batch = count;
				count = (int)ceil((double)((float)count * step) - 0.001);
				tick->made = count;
			}
			for (; count > 0; count--) {
				EmitParticle();
			}
		} else if (this->emitElapsed % (60 / perSecond) == 0) {
			EmitParticle();
		}
	}
	if ((g_effectKinds[this->effectKind].flags & 4) && this->aliveCount <= 0 && this->emitDuration >= 0 && this->emitElapsed >= this->emitDuration) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		return;
	}
	if (this->emitDuration < 0) {
		this->emitElapsed = this->emitElapsed + 1;
	} else if (this->emitElapsed < this->emitDuration) {
		this->emitElapsed = this->emitElapsed + 1;
	}
	this->age++;
	this->drawnSinceUpdate = 0;
}

// Address: 0x00063760
// Status: matching
// The ring-buffer slot is an if/else (ternary) on `t + trailNext`, which puts
// the trail length in ecx for the whole loop body; the first trail loop
// multiplies by `t + 1`, which VC7 strength-reduces to its own counter
// (initialized after the hoisted invariants). The buffer is reread from
// vertexBuffer for each call. `0 < p->trailLength` (operand order only) fixes the
// base/index order of the trail reads ([base + slot*12 + 4]).
// Draws a system of kind 0 (one point sprite per particle): copies the
// position of each particle in the sorted order (blended toward the position at
// targetPositions by its age when targetBlend is positive), its colour, and for a trail
// the line behind it, each point with the alpha fading by its place in the
// trail, then moves the points into the buffer and draws them.
void CParticleSystem::DrawKind0() {
	D3DVECTOR * other = this->targetPositions;
	float * data = NULL;
	int n = 0;
	CollectVisible();
	if (this->sortCount != 0) {
		int s;
		for (s = 0; s < this->sortCount; s++) {
			int index = this->sortOrder[s];
			Particle * p = this->particles[index];
			if (this->targetBlend > 0.0f && this->targetPositions) {
				this->points[n].position.x = other[p->age].x * this->targetBlend + (1.0f - this->targetBlend) * p->position.x;
				this->points[n].position.y = other[p->age].y * this->targetBlend + (1.0f - this->targetBlend) * p->position.y;
				this->points[n].position.z = other[p->age].z * this->targetBlend + (1.0f - this->targetBlend) * p->position.z;
			} else {
				this->points[n].position.x = p->position.x;
				this->points[n].position.y = p->position.y;
				this->points[n].position.z = p->position.z;
			}
			DWORD colour = ParticleColour(index);
			int alpha = colour >> 24;
			this->points[n].colour = colour;
			n++;
			if (n >= this->params.count) {
				break;
			}
			if (p->trailLength != 0) {
				int t = 0;
				if (this->params.trailMode == 0) {
					float stepX = ((p->position.x - this->previousPositions[index].x) * p->trailScale) / (float)this->params.trailLength;
					float stepY = ((p->position.y - this->previousPositions[index].y) * p->trailScale) / (float)this->params.trailLength;
					float stepZ = ((p->position.z - this->previousPositions[index].z) * p->trailScale) / (float)this->params.trailLength;
					if (p->trailLength > 0) {
						do {
							this->points[n].position.x = p->position.x - stepX * (float)(t + 1);
							this->points[n].position.y = p->position.y - stepY * (float)(t + 1);
							this->points[n].position.z = p->position.z - stepZ * (float)(t + 1);
							DWORD faded = ((int)((1.0f - (1.0f - (float)this->params.trailFade * 0.01f) * (float)(t + 1) / p->trailLength) * (float)alpha) << 24) | (colour & 0xFFFFFF);
							this->points[n].colour = faded;
							n++;
							if (n >= this->params.count) {
								break;
							}
							t++;
						} while (t < p->trailLength);
					}
					if (t < this->params.trailLength) {
						break;
					}
				} else {
					if (0 < p->trailLength) {
						do {
							int slot = t + p->trailNext >= p->trailLength ? p->trailNext - p->trailLength + t : t + p->trailNext;
							this->points[n].position.x = p->trail[slot].x;
							this->points[n].position.y = p->trail[slot].y;
							this->points[n].position.z = p->trail[slot].z;
							this->points[n].colour = ((int)((1.0f - (1.0f - (float)this->params.trailFade * 0.01f) * (t + 1) / p->trailLength) * (float)alpha) << 24) | (colour & 0xFFFFFF);
							n++;
							if (n >= this->params.count) {
								break;
							}
							t++;
						} while (t < p->trailLength);
					}
					if (t < this->params.trailLength) {
						break;
					}
				}
			}
		}
		this->vertexBuffer->LockVertices((BYTE * *)&data, 0x20);
		memcpy(data, this->points, n * sizeof(PointVertex));
		this->vertexBuffer->UnlockVertices();
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->params.textureKey)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->params.textureKey);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->params.textureKey));
		}
		g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
		if (this->params.alignToCamera_MAYBE) {
			MultiMatrix(this->inverseRotation);
		}
		this->vertexBuffer->SelectVertexShader();
		this->vertexBuffer->SetStreamSource(0);
		g_pMGameGLInterface->EnablePointSprites(this->params.sizes[0]);
		this->vertexBuffer->DrawPointList(n);
		g_pMGameGLInterface->ResetStage3();
	}
}

// One vertex of the trail of a particle of kind 2 (the arguments are
// evaluated last to first, as in the original).
static inline void setTrailVertex(CParticleSystem * system, int n, D3DVECTOR * point, float width, float height, int angle, DWORD colour) {
	system->quadVertices[n].position.x = point->x;
	system->quadVertices[n].position.y = point->y;
	system->quadVertices[n].position.z = point->z;
	system->quadVertices[n].width = width;
	system->quadVertices[n].height = height;
	system->quadVertices[n].angle = angle;
	system->quadVertices[n].colour = colour;
	system->quadVertices[n].number = n;
}

// Address: 0x00063BA0
// Status: matching
// Both trail branches share the colour temporary. Keeping it outside the
// branches lets the compiler reuse its integer-conversion stack slot; a
// separate temporary in each loop allocates different slots.
// Draws a system of kind 2 (one quad of four vertices per particle and per
// point of its trail, turned by the angle of the system through a quaternion).
void CParticleSystem::DrawKind1() {
	D3DVECTOR * other = this->targetPositions;
	D3DVECTOR point;
	CollectVisible();
	int n = 0;
	if (this->sortCount != 0) {
		if (this->params.alignToCamera_MAYBE) {
			MultiMatrix(this->inverseRotation);
		}
		int angles[4];
		int i;
		for (i = 0; i < 4; i++) {
			angles[i] = (int)(this->rotation[i] * 182.04445f);
		}
		RotateCoord(angles, 0);
		Quat q;
		q = AxisAngle(this->params.direction, this->rotation[3]);
		Quaternion((MGLQUATERNION *)&q);
		int s;
		for (s = 0; s < this->sortCount; s++) {
			QuadVertex * vertex = &this->quadVertices[n];
			int index = this->sortOrder[s];
			Particle * p = this->particles[index];
			D3DVECTOR pos;
			if (!(this->targetBlend > 0.0f) || this->targetPositions == NULL) {
				pos.x = p->position.x;
				pos.y = p->position.y;
				pos.z = p->position.z;
			} else {
				float inverse = 1.0f - this->targetBlend;
				D3DVECTOR * target = &other[p->age];
				pos.x = inverse * p->position.x + target->x * this->targetBlend;
				pos.y = inverse * p->position.y + target->y * this->targetBlend;
				pos.z = inverse * p->position.z + target->z * this->targetBlend;
			}
			vertex->position.x = pos.x;
			vertex->position.y = pos.y;
			vertex->position.z = pos.z;
			DWORD colour = ParticleColour(index);
			int alpha = colour >> 24;
			vertex->angle = (int)(p->angles[2] * 182.04445f);
			vertex->width = ParticleCoord(index, 0);
			vertex->height = ParticleCoord(index, 1);
			vertex->colour = colour;
			vertex->number = n;
			SetQuad(n, index);
			n++;
			if (n >= this->params.count) {
				break;
			}
			if (p->trailLength > 0) {
				DWORD trailColour;
				int t;
				if (this->params.trailMode == 0) {
					float stepX = ((p->position.x - this->previousPositions[index].x) * p->trailScale) / (float)this->params.trailLength;
					float stepY = ((p->position.y - this->previousPositions[index].y) * p->trailScale) / (float)this->params.trailLength;
					float stepZ = ((p->position.z - this->previousPositions[index].z) * p->trailScale) / (float)this->params.trailLength;
					for (t = 0; t < p->trailLength; t++) {
						point.x = pos.x - stepX * (float)(t + 1);
						point.y = pos.y - stepY * (float)(t + 1);
						point.z = pos.z - stepZ * (float)(t + 1);
						trailColour = ((int)((1.0f - (1.0f - (float)this->params.trailFade * 0.01f) * (float)(t + 1) / p->trailLength) * (float)alpha) << 24) | (colour & 0xFFFFFF);
						setTrailVertex(this, n, &point, ParticleCoord(index, 0), ParticleCoord(index, 1), (int)(p->angles[2] * 182.04445f), trailColour);
						SetQuad(n, index);
						n++;
						if (n >= this->params.count) {
							break;
						}
					}
					if (t < this->params.trailLength) {
						break;
					}
				} else {
					for (t = 0; t < p->trailLength; t++) {
						int slot = t + p->trailNext >= p->trailLength ? p->trailNext - p->trailLength + t : t + p->trailNext;
						D3DVECTOR * from = &p->trail[slot];
						point = *from;
						trailColour = ((int)((1.0f - (1.0f - (float)this->params.trailFade * 0.01f) * (t + 1) / p->trailLength) * (float)alpha) << 24) | (colour & 0xFFFFFF);
						setTrailVertex(this, n, &point, ParticleCoord(index, 0), ParticleCoord(index, 1), (int)(p->angles[2] * 182.04445f), trailColour);
						SetQuad(n, index);
						n++;
						if (n >= this->params.count) {
							break;
						}
					}
					if (t < this->params.trailLength) {
						break;
					}
				}
			}
		}
		g_effectQuads->RefillCopy((const DWORD *)this->quadCorners, n);
		g_effectQuads->FillQuads((const QuadDesc *)this->quadVertices, n, sizeof(QuadVertex));
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->params.textureKey)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->params.textureKey);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->params.textureKey));
		}
		g_effectQuads->DrawQuads(n);
	}
}

// Address: 0x00064170
// Status: matching
// The frame: `size` has three floats (one per axis of ParticleCoord) though
// two are filled; one `point` serves both trail loops; the trail counter is
// set to 0 in each branch; the first trail loop multiplies by `j + 1` (VC7's
// own counter); the buffer is reread from vertexBuffer for each call.
// Draws a system of kind 1 (two triangles per particle and per point of its
// trail, in the plane facing the camera): the camera's inverse turns the
// corner offsets of the unit quad; a particle with an angle (angles[2]) turns them
// by it again. The corners are kept away from zero (0.001) first.
void CParticleSystem::DrawKind2() {
	float inverse[16];
	Quat q;
	float m[16];
	int angles[4];
	D3DVECTOR corners[4];
	D3DVECTOR t[4];
	D3DVECTOR point;
	CollectVisible();
	int n = 0;
	if (this->sortCount != 0) {
		PushMatrix();
		LoadMatrix(this->cameraMatrix);
		if (this->params.alignToCamera_MAYBE) {
			MultiMatrix(this->inverseRotation);
		}
		int i;
		for (i = 0; i < 4; i++) {
			angles[i] = (int)(this->rotation[i] * 182.04445f);
		}
		RotateCoord(angles, 0);
		q = AxisAngle(this->params.direction, this->rotation[3]);
		Quaternion((MGLQUATERNION *)&q);
		StoreMatrix(m);
		if (m[0] <= 0.001f && m[0] >= 0.0f) {
			m[0] = 0.001f;
		} else if (m[0] >= -0.001f && m[0] <= 0.0f) {
			m[0] = -0.001f;
		}
		if (m[5] <= 0.001f && m[5] >= 0.0f) {
			m[5] = 0.001f;
		} else if (m[5] >= -0.001f && m[5] <= 0.0f) {
			m[5] = -0.001f;
		}
		if (m[10] <= 0.001f && m[10] >= 0.0f) {
			m[10] = 0.001f;
		} else if (m[10] >= -0.001f && m[10] <= 0.0f) {
			m[10] = -0.001f;
		}
		LoadMatrix(m);
		InverseMatrix();
		StoreMatrix(inverse);
		TransformNormal(&t[0].x, &g_unitQuadOffsets[0].x);
		TransformNormal(&t[1].x, &g_unitQuadOffsets[1].x);
		TransformNormal(&t[2].x, &g_unitQuadOffsets[2].x);
		TransformNormal(&t[3].x, &g_unitQuadOffsets[3].x);
		PopMatrix();
		corners[0] = t[0];
		corners[1] = t[1];
		corners[2] = t[2];
		corners[3] = t[3];
		if (this->params.alignToCamera_MAYBE) {
			MultiMatrix(this->inverseRotation);
		}
		PushMatrix();
		int s;
		for (s = 0; s < this->sortCount; s++) {
			int index = this->sortOrder[s];
			Particle * p = this->particles[index];
			DWORD colour = ParticleColour(index);
			DWORD alpha = colour >> 24;
			float size[3]; // the three axes of ParticleCoord, two used
			i = 0;
			do {
				size[i] = ParticleCoord(index, i);
				i++;
			} while (i <= 1);
			if (p->angles[2] != 0.0f) {
				LoadMatrix(inverse);
				RotateZ((int)(p->angles[2] * 182.04445f));
				ScaleX(size[0]);
				ScaleY(size[1]);
				TransformNormal(&corners[2].x, &g_unitQuadOffsets[2].x);
				TransformNormal(&corners[3].x, &g_unitQuadOffsets[3].x);
				MakeQuadFromAxes(this->triangleVertices + n * 6, &p->position, corners, colour);
			} else {
				MakeQuad(this->triangleVertices + n * 6, &p->position, t, size[0], size[1], colour);
			}
			if (this->params.frameColumns) {
				SetTriangles(n, index);
			}
			n++;
			if (n >= this->params.count) {
				break;
			}
			if (p->trailLength != 0) {
				int j;
				if (this->params.trailMode == 0) {
					j = 0;
					float stepX = ((p->position.x - this->previousPositions[index].x) * p->trailScale) / (float)this->params.trailLength;
					float stepY = ((p->position.y - this->previousPositions[index].y) * p->trailScale) / (float)this->params.trailLength;
					float stepZ = ((p->position.z - this->previousPositions[index].z) * p->trailScale) / (float)this->params.trailLength;
					if (p->trailLength > 0) {
						do {
							point.x = p->position.x - stepX * (float)(j + 1);
							point.y = p->position.y - stepY * (float)(j + 1);
							point.z = p->position.z - stepZ * (float)(j + 1);
							DWORD faded = ((int)((1.0f - (1.0f - (float)this->params.trailFade * 0.01f) * (float)(j + 1) / p->trailLength) * (float)alpha) << 24) | (colour & 0xFFFFFF);
							if (p->angles[2] != 0.0f) {
								MakeQuadFromAxes(this->triangleVertices + n * 6, &point, corners, faded);
							} else {
								MakeQuad(this->triangleVertices + n * 6, &point, t, size[0], size[1], faded);
							}
							if (this->params.frameColumns) {
								SetTriangles(n, index);
							}
							n++;
							if (n >= this->params.count) {
								break;
							}
							j++;
						} while (j < p->trailLength);
					}
					if (j < p->trailLength) {
						break;
					}
				} else {
					j = 0;
					if (p->trailLength > 0) {
						do {
							int slot = j + p->trailNext >= p->trailLength ? p->trailNext - p->trailLength + j : j + p->trailNext;
							point = p->trail[slot];
							DWORD faded = ((int)((1.0f - (1.0f - (float)this->params.trailFade * 0.01f) * (j + 1) / p->trailLength) * (float)alpha) << 24) | (colour & 0xFFFFFF);
							if (p->angles[2] != 0.0f) {
								MakeQuadFromAxes(this->triangleVertices + n * 6, &point, corners, faded);
							} else {
								MakeQuad(this->triangleVertices + n * 6, &point, t, size[0], size[1], faded);
							}
							if (this->params.frameColumns) {
								SetTriangles(n, index);
							}
							n++;
							if (n >= this->params.count) {
								break;
							}
							j++;
						} while (j < p->trailLength);
					}
					if (j < p->trailLength) {
						break;
					}
				}
			}
		}
		PopMatrix();
		float * data;
		this->vertexBuffer->LockVertices((BYTE * *)&data, 0x20);
		memcpy(data, this->triangleVertices, n * 6 * sizeof(TriangleVertex));
		this->vertexBuffer->UnlockVertices();
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->params.textureKey)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->params.textureKey);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->params.textureKey));
		}
		g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
		this->vertexBuffer->SelectVertexShader();
		this->vertexBuffer->SetStreamSource(0);
		this->vertexBuffer->DrawTriangleList(n * 2);
	}
}

// The vector CreateEffectTurned turns the normal of an effect into: object-private
// scratch, like s_systemsSize
// Address: 0x00251DC8
static D3DVECTOR s_effectNormal = {0};

// The last answer of IsOver, whether an effect is over.
// Address: 0x00251DD4
int g_effectOver = 0;

// Address: 0x000649D0
// Status: matching
// Draws a system of kind 3 (a mesh per particle and per point of its trail):
// the mesh object at mesh is drawn with the particle's position, facing
// (for params.facing == 2 the yaw and pitch of its direction), spin and size,
// its alpha in the mesh's alpha. Original defect: the counter of the trail
// is also the counter of the size loop, which leaves it at 3, so the trail
// advances by 4 and a short trail ends the drawing.
void CParticleSystem::DrawKind3() {
	D3DVECTOR flat;
	g_lpActMan->GetAction(eACTID_FILEMANAGER);
	CollectVisible();
	if (this->sortCount != 0) {
		this->mesh->flags &= ~8;
		if (this->params.meshFlags) {
			if (g_lighting != 1) {
				g_lighting = 1;
				g_pMGameGLInterface->setLighting(TRUE);
			}
		} else if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		int n = 0;
		int s;
		for (s = 0; s < this->sortCount; s++) {
			int index = this->sortOrder[s];
			Particle * p = this->particles[index];
			DWORD colour = ParticleColour(index);
			this->mesh->alphaOverride = (float)(int)(colour >> 24) * 0.003921569f;
			PushMatrix();
			if (this->params.alignToCamera_MAYBE) {
				MultiMatrix(this->inverseRotation);
			}
			SetTranslateTransformedCoord(&p->position.x);
			if (this->params.facing == 1 && this->params.alignToCamera_MAYBE == 0) {
				MultiMatrix(this->inverseRotation);
			}
			if (this->params.facing == 2) {
				D3DVECTOR * direction = &p->direction;
				p->yaw = DirectionYaw(direction);
				flat.x = direction->x;
				flat.y = direction->y;
				flat.z = direction->z;
				vNormalized(&flat, &flat);
				p->pitch = ACos(flat.y);
				RotateY(p->yaw);
				RotateX(p->pitch);
			}
			int angles[3];
			angles[0] = (int)(p->baseAngles[0] * 182.04445f);
			angles[1] = (int)(p->baseAngles[1] * 182.04445f);
			angles[2] = (int)(p->baseAngles[2] * 182.04445f);
			RotateCoord(angles, 0);
			angles[0] = (int)(p->angles[0] * 182.04445f);
			angles[1] = (int)(p->angles[1] * 182.04445f);
			angles[2] = (int)(p->angles[2] * 182.04445f);
			RotateCoord(angles, 0);
			float size[3];
			int i = 0;
			do {
				size[i] = ParticleCoord(index, i);
				i++;
			} while (i <= 2);
			ScaleCoord(size);
			if (this->meshFrames == NULL) {
				this->mesh->Draw(NULL, 0.0f);
			} else {
				this->mesh->Draw(this->meshFrames, p->frame);
			}
			PopMatrix();
			n++;
			if (n >= this->params.count) {
				return;
			}
			if (p->trailLength != 0) {
				float stepX = ((p->position.x - this->previousPositions[index].x) * p->trailScale) / (float)this->params.trailLength;
				float stepY = ((p->position.y - this->previousPositions[index].y) * p->trailScale) / (float)this->params.trailLength;
				float stepZ = ((p->position.z - this->previousPositions[index].z) * p->trailScale) / (float)this->params.trailLength;
				i = 0;
				if (p->trailLength > 0) {
					do {
						i++;
						D3DVECTOR point;
						point.x = p->position.x - stepX * (float)i;
						point.y = p->position.y - stepY * (float)i;
						point.z = p->position.z - stepZ * (float)i;
						PushMatrix();
						SetTranslateTransformedCoord(&point.x);
						if (this->params.facing == 1 && this->params.alignToCamera_MAYBE == 0) {
							MultiMatrix(this->inverseRotation);
						}
						if (this->params.facing == 2) {
							D3DVECTOR * direction = &p->direction;
							p->yaw = DirectionYaw(direction);
							flat.x = direction->x;
							flat.y = direction->y;
							flat.z = direction->z;
							vNormalized(&flat, &flat);
							p->pitch = ACos(flat.y);
							RotateY(p->yaw);
							RotateX(p->pitch);
						}
						angles[0] = (int)(p->baseAngles[0] * 182.04445f);
						angles[1] = (int)(p->baseAngles[1] * 182.04445f);
						angles[2] = (int)(p->baseAngles[2] * 182.04445f);
						RotateCoord(angles, 0);
						angles[0] = (int)(p->angles[0] * 182.04445f);
						angles[1] = (int)(p->angles[1] * 182.04445f);
						angles[2] = (int)(p->angles[2] * 182.04445f);
						RotateCoord(angles, 0);
						i = 0;
						do {
							size[i] = ParticleCoord(index, i);
							i++;
						} while (i <= 2);
						ScaleCoord(size);
						if (this->meshFrames == NULL) {
							this->mesh->Draw(NULL, 0.0f);
						} else {
							this->mesh->Draw(this->meshFrames, p->frame);
						}
						PopMatrix();
						n++;
						if (n >= this->params.count) {
							break;
						}
						i++;
					} while (i < p->trailLength);
				}
				if (i < p->trailLength) {
					return;
				}
			}
		}
	}
}

// Address: 0x00064E30
// Status: matching
// Draws the system. A system that waits (startDelay) counts that down instead.
// The matrices of the camera (cameraMatrix) and its inverse without the position
// (inverseRotation) are taken first; the phases 2, 7 and 12 hide the system (it is
// not drawn, and SetMeshLight sets the light of its mesh); a system that is culled by a sphere
// (culledBySphere) is not drawn when the sphere is outside the view. The draw then
// sets alpha blending, no fog, the blend factors of the system
// (g_blendFactors) and the position, angles and orientation, and calls the draw
// of the kind (params.kind).
void CParticleSystem::DrawListDefault(unsigned phase) {
	D3DVECTOR4 sphere;
	Quat q;
	int angles[4];
	if (this->startDelay > 0) {
		{ extern BOOL g_draw60; if (g_draw60) this->startDelay--; }
		return;
	}
	StoreMatrix(this->cameraMatrix);
	PushMatrix();
	InverseMatrix();
	StoreMatrix(this->inverseRotation);
	this->inverseRotation[14] = 0.0f;
	this->inverseRotation[13] = 0.0f;
	this->inverseRotation[12] = 0.0f;
	PopMatrix();
	if (phase == 2 || phase == 7 || phase == 0xC) {
		this->m_fZ = 0.0f;
		SetMeshLight();
		return;
	}
	if (this->culledBySphere != 0) {
		TransformVertex(&sphere.x, &this->params.position.x);
		sphere.w = this->radius;
		if (g_pMGameGLInterface->SphereVisibility(&sphere) == 0) {
			return;
		}
	}
	this->drawnSinceUpdate++;
	if (CameraDistance() == 0) {
		return;
	}
	if (this->aliveCount <= 0) {
		return;
	}
	if (this->enabled == 0) {
		return;
	}
	if (g_alphaBlendEnabled != 1) {
		g_alphaBlendEnabled = 1;
		g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
	}
	this->savedFogEnable = g_fogEnable;
	if (g_fogEnable != FALSE) {
		g_fogEnable = FALSE;
		g_pMGameGLInterface->setFogEnable(FALSE);
	}
	g_pMGameGLInterface->SetBlendFunc(g_blendFactors[this->params.blendMode][0], g_blendFactors[this->params.blendMode][1]);
	g_pMGameGLInterface->SetDepthWriteEnable(FALSE);
	PushMatrix();
	if (this->params.localSpace == 1) {
		SetTranslateTransformedCoord(&this->params.position.x);
	}
	angles[0] = (int)(this->rotation[0] * 182.04445f);
	angles[1] = (int)(this->rotation[1] * 182.04445f);
	angles[2] = (int)(this->rotation[2] * 182.04445f);
	angles[3] = (int)(this->rotation[3] * 182.04445f);
	RotateCoord(angles, 0);
	q = AxisAngle(this->params.direction, this->rotation[3]);
	Quaternion((MGLQUATERNION *)&q);
	switch (this->params.kind) {
	case 0:
		g_pMGameGLInterface->SetCullMode(0);
		if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		DrawKind0();
		g_pMGameGLInterface->SetCullMode(1);
		break;
	case 1:
		if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		DrawKind2();
		break;
	case 3:
		if (this->params.meshFlags & 2) {
			g_pMGameGLInterface->SetCullMode(0);
		} else {
			g_pMGameGLInterface->SetCullMode(1);
		}
		DrawKind3();
		if (this->params.meshFlags & 2) {
			g_pMGameGLInterface->SetCullMode(1);
		}
		break;
	case 2:
		g_pMGameGLInterface->SetCullMode(0);
		if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		DrawKind1();
		g_pMGameGLInterface->SetCullMode(1);
		break;
	}
	PopMatrix();
	g_pMGameGLInterface->SetDepthWriteEnable(TRUE);
	g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
	if (g_fogEnable != this->savedFogEnable) {
		g_fogEnable = this->savedFogEnable;
		g_pMGameGLInterface->setFogEnable(this->savedFogEnable);
	}
}

// Address: 0x000651E0
// Status: matching
// The two early tests are separate `return -1` statements: joined with `||`
// (or nested) VC7 moves the shared return block behind the function and
// pushes every register at the entry. The zero vectors are memset (the
// original's `xor; lea; mov [eax], reg` x3, where field stores of 0.0f share
// one zero register with the null tests), and the call for the linked
// settings is written out for both ends (the original's branches around the
// pushes are the two calls tail-merged).
// Makes the effect of a kind (an entry of g_effectKinds, whose settings and
// endSettings are the settings it starts with and ends with) as a child of this
// action, and returns the number of its system, or -1 when the kind has no
// settings, the kind 6 effect is not available or the systems would use more
// than 0x200000 bytes. The kind 7 is made as 9. See MakeQuadSystem, which makes
// the linked systems.
int CEffectManager::CreateEffect(int kind, D3DVECTOR * position, D3DVECTOR * normal) {
	ParticleParams * settings = (ParticleParams *)g_effectKinds[kind].settings;
	ParticleParams * endSettings = (ParticleParams *)g_effectKinds[kind].endSettings;
	if (kind >= 0x84) {
		return -1;
	}
	if (settings == NULL) {
		return -1;
	}
	if (kind == 6) {
		if ((getMissionFlags5Inverted() & 0x80) == 0) {
			return -1;
		}
	}
	int size = SystemSize(settings);
	if ((UINT)(s_systemsSize + size) > 0x200000) {
		return -1;
	}
	if (kind == 7) {
		kind = 9;
	}
	CParticleSystem * system = new CParticleSystem(this, (eACTID)-1, (eACTFLAG)0x1000, settings, endSettings, size);
	system->effectKind = kind;
	if (position) {
		system->params.position = *position;
	} else {
		memset(&system->params.position, 0, sizeof(D3DVECTOR));
	}
	if (normal) {
		system->params.direction = *normal;
		vNormalized(&system->params.direction, &system->params.direction);
	} else {
		memset(&system->params.direction, 0, sizeof(D3DVECTOR));
		system->params.direction.y = 1.0f;
	}
	system->radius = g_effectKinds[kind].radius;
	if (g_effectKinds[kind].flags & 1) {
		system->agesOutOfView = 1;
	}
	if (g_effectKinds[kind].flags & 2) {
		system->culledBySphere = 1;
	}
	if (settings->next) {
		if (endSettings == NULL) {
			system->linkedHandle = MakeQuadSystem(kind, NULL, settings->next, NULL, position, normal);
		} else {
			system->linkedHandle = MakeQuadSystem(kind, NULL, settings->next, endSettings->next, position, normal);
		}
	}
	return system->handle;
}

// Address: 0x000653D0
// Status: matching
// The same for a system that has the action number id as its parent (found
// by CActMan::GetAction) and madeOnAction set (memset zeros and two calls for
// the linked settings as there).
int CEffectManager::CreateEffectOn(eACTID id, int kind, D3DVECTOR * position, D3DVECTOR * normal) {
	ParticleParams * settings = (ParticleParams *)g_effectKinds[kind].settings;
	ParticleParams * endSettings = (ParticleParams *)g_effectKinds[kind].endSettings;
	if (kind >= 0x84 || settings == NULL) {
		return -1;
	}
	if (kind == 6) {
		if ((getMissionFlags5Inverted() & 0x80) == 0) {
			return -1;
		}
	} else if (kind == 7) {
		kind = 9;
	}
	int size = SystemSize(settings);
	if ((UINT)(s_systemsSize + size) > 0x200000) {
		return -1;
	}
	CParticleSystem * system = new CParticleSystem(this, id, (eACTFLAG)0x1000, settings, endSettings, size);
	CActBase * parent = g_lpActMan->GetAction(id);
	system->effectKind = kind;
	system->madeOnAction = 1;
	if (position) {
		system->params.position = *position;
	} else {
		memset(&system->params.position, 0, sizeof(D3DVECTOR));
	}
	if (normal) {
		system->params.direction = *normal;
		vNormalized(&system->params.direction, &system->params.direction);
	} else {
		memset(&system->params.direction, 0, sizeof(D3DVECTOR));
		system->params.direction.y = 1.0f;
	}
	system->radius = g_effectKinds[kind].radius;
	if (g_effectKinds[kind].flags & 1) {
		system->agesOutOfView = 1;
	}
	if (g_effectKinds[kind].flags & 2) {
		system->culledBySphere = 1;
	}
	if (settings->next) {
		if (endSettings == NULL) {
			system->linkedHandle = MakeQuadSystem(kind, parent, settings->next, NULL, position, normal);
		} else {
			system->linkedHandle = MakeQuadSystem(kind, parent, settings->next, endSettings->next, position, normal);
		}
	}
	return system->handle;
}

// Address: 0x000655D0
// Status: matching
// Makes the effect of a kind with its normal (the one of the settings) turned
// by the angles; -1 when the kind has no settings.
int CEffectManager::CreateEffectTurned(eACTID id, int kind, D3DVECTOR * position, int * angles) {
	if (g_effectKinds[kind].settings == NULL) {
		return -1;
	}
	PushMatrix();
	IdentityMatrix();
	RotateCoord(angles, 0);
	TransformNormal(&s_effectNormal.x, &((ParticleParams *)g_effectKinds[kind].settings)->direction.x);
	PopMatrix();
	return CreateEffectOn(id, kind, position, &s_effectNormal);
}

// Address: 0x00065640
// Status: matching
// Makes an effect of a kind without a parent action (the action 0xE8 is
// found first).
int __cdecl MakeEffect(int kind, D3DVECTOR * position, int * angles) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (!effects) {
		return 0;
	}
	return effects->CreateEffectTurned((eACTID)-1, kind, position, angles);
}

// Address: 0x00065670
// Status: matching
// The same with the parent action given.
int __cdecl MakeEffectOn(eACTID id, int kind, D3DVECTOR * position, int * angles) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (!effects) {
		return 0;
	}
	return effects->CreateEffectTurned(id, kind, position, angles);
}

// start * (1 - t) + end * t
static inline float blend(float t, float start, float end) {
	return (1.0f - t) * start + t * end;
}
static inline int blendInt(float t, int start, int end) {
	return (int)(start * (1.0f - t) + end * t);
}

// The angle in 16-bit units of t (0 to 1) of so many degrees
static inline int angleOf(float t, float range) {
	float degrees = t * range;
	return (int)(degrees * 182.04445f);
}

// Frees a particle with its trail. Exec0Default writes the same out in place, where
// VC7 would keep a call to this.
static inline void freeParticle(Particle * particle) {
	if (particle->trail) {
		delete particle->trail;
	}
	delete particle;
}

// Address: 0x000656B0
// Status: matching
// CParticleSystem::`scalar_deleting_destructor', generated with the vtable.

extern const UINT g_blendFactors[3][2];
// Address: 0x001CAF90
const UINT g_blendFactors[3][2] = { { 0x302, 0x303 }, { 0x302, 1 }, { 0x306, 0 } };

// Address: 0x001CAFA8
const QuadCorner g_unitQuad[4] = {
	{ -0.5f, 0.5f, 0.0f, 0.0f, 0.0f },
	{ 0.5f, 0.5f, 0.0f, 1.0f, 0.0f },
	{ -0.5f, -0.5f, 0.0f, 0.0f, 1.0f },
	{ 0.5f, -0.5f, 0.0f, 1.0f, 1.0f }
};

// Address: 0x001FB7D0
int g_systemCounter = 1;

// Address: 0x001FB7D4
D3DVECTOR g_unitQuadOffsets[4] = { { -0.5f, 0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f }, { -0.5f, -0.5f, 0.0f }, { 0.5f, -0.5f, 0.0f } };

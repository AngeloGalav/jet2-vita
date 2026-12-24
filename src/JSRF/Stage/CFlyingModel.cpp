/* JSRF Decompilation: JSRF/Stage/CFlyingModel.cpp
Object 0x00100F40-0x00101BDD: the action CFlyingModel (vtable 0x001D1D48, 16
slots; the exception handler 0x00189868 serves its constructor and its
destructor).

Type 0 keeps four control points (points) of a curve (curve, made by
MakeCubicCurve) from the screen position of the camera target to a place beside
it and draws the model along the curve at t; type 1 starts at the camera
target, flies off with a velocity, falls and turns and fades out.
Data: 0x0021FF98-0x0021FFB7 (the tables of states), 0x0021FFB8 (the offsets of
the curve, 8 floats per player and camera count; read, not written, here).
*/

#include "CFlyingModel.hpp"
#include "../Files/Files.hpp"
#include "../Player/CPlayer.hpp"
#include "../Event/PlayerCamera.hpp"
#include "../Core/TickRate.hpp"

// The flags the draw list sets (drawn, visible) are read as "drawn in the last 60 Hz frame": the draws of a frame set
// bit 0, the frame's last Exec1 moves it to bit 1, where the ticks after the frame's first read it. A tick that is
// not drawn therefore takes nothing away, and at 60 Hz a flag is what it was.
static inline BOOL Seen(int flag) {
	return (flag & (g_frame ? 1 : 2)) != 0;
}

static inline void SeenFrameEnd(int * flag) {
	if (g_frame && g_drawFollows) *flag = (*flag & 1) ? 2 : 0;
}

// The state functions of the two types: start, Exec0, Exec1, draw
// Address: 0x0021FF98
static FlyingModelState g_flyingModelStarts[2] = {
	&CFlyingModel::AllocCurvePoints,
	&CFlyingModel::LaunchFromTarget,
};
// Address: 0x0021FFA0
static FlyingModelState g_flyingModelUpdates[2] = {
	&CFlyingModel::MoveAlongCurve,
	&CFlyingModel::UpdateLaunch,
};
// Address: 0x0021FFA8
static FlyingModelState g_flyingModelExec1[2] = {
	&CFlyingModel::Nop0Arg,
	&CFlyingModel::CheckAlive,
};
// Address: 0x0021FFB0
static FlyingModelDraw g_flyingModelDraws[2] = {
	&CFlyingModel::DrawCurve,
	&CFlyingModel::DrawLaunch,
};

// Address: 0x00100F40
// Status: matching
// Makes the model modelKind (1-4, kind 4 has a second model) of the type type for the owner
// ownerId; throwAngle is the angle of the throw.
CFlyingModel::CFlyingModel(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId, int type, int modelKind, float throwAngle) :
	CActBase(lpParent, ActID, ActFlag) {
	memset(&this->buffer, 0, sizeof(this->buffer) + sizeof(this->spare_MAYBE));
	this->model = NULL;
	this->animation = NULL;
	this->animFrame = 0.0f;
	this->model2 = NULL;
	this->spare1_MAYBE = 0;
	this->spare2_MAYBE = 0;
	this->curve = NULL;
	this->points = NULL;
	this->t = 0.0f;
	this->alive = 1;
	this->ownerId = ownerId;
	this->type = type;
	this->throwAngle = throwAngle;
	this->player = 0;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(ownerId);
	if (owner != NULL) {
		this->player = owner->PlayerCursor();
	}
	this->state = 0;
	this->radius = 1.0f;
	this->spare4_MAYBE = 0;
	this->alpha = 1.0f;
	this->counter = 0;
	this->flags = 0;
	this->speed = 0x1555;
	switch (modelKind) {
	case 1:
		this->model = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 1);
		break;
	case 2:
		this->model = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 3);
		break;
	case 3:
		this->model = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0xB);
		break;
	case 4:
		this->model = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0xC);
		this->model2 = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0xD);
		break;
	default:
		this->model = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0);
		break;
	}
	if (this->model != NULL) {
		this->model->flags &= ~8;
		this->radius = this->model->meshes->sphere.w;
	}
	if (this->model2 != NULL) {
		this->model2->flags &= ~8;
	}
	(this->*g_flyingModelStarts[this->type])();
	this->scale[0] = 1.0f;
	this->scale[1] = 1.0f;
	this->scale[2] = 1.0f;
	this->rotation[0] = 0;
	this->rotation[1] = 0;
	this->rotation[2] = 0;
}

// Address: 0x00101100
// Status: matching
CFlyingModel::~CFlyingModel() {
	if (this->buffer != NULL) {
		delete this->buffer;
	}
	if (this->points != NULL) {
		FreeAligned16(this->points);
	}
	if (this->curve != NULL) {
		this->curve->Release();
	}
}

// Address: 0x00101180
// Status: matching
void CFlyingModel::Exec0Default() {
	TICK_EVERY(this);
	(this->*g_flyingModelUpdates[this->type])();
}

// Address: 0x00101190
// Status: matching
void CFlyingModel::Exec1Default() {
	(this->*g_flyingModelExec1[this->type])();
}

// Address: 0x001011A0
// Status: matching
void CFlyingModel::DrawListDefault(unsigned phase) {
	(this->*g_flyingModelDraws[this->type])(phase);
}

// 0x00011C90 (folded): the empty Exec1 of the type 0

// Address: 0x001011B0
// Status: matching
// Type 0 starts: the four points of the curve and where the model starts.
void CFlyingModel::AllocCurvePoints() {
	this->points = (CurvePoint *)AllocAligned16(4 * sizeof(CurvePoint));
	this->offset.x = -32.0f;
	this->offset.y = 24.0f;
	this->offset.z = 0.0f;
	this->spare3_MAYBE = 0;
}

// Address: 0x001011E0
// Status: matching
// Type 1 starts: the camera target of the owner's player in the view (position and a
// velocity from the player's direction and the angle of the throw); without a
// target it ends at once.
void CFlyingModel::LaunchFromTarget() {
	float origin[3];
	origin[0] = 0.0f;
	origin[1] = 0.0f;
	origin[2] = 0.0f;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	CActBase * parent = g_lpActMan->GetAction(owner->cameraId)->m_lpParent;
	if (parent != NULL) {
		PushMatrix();
		SetTranslateTransformedCoord((float *)&((CPlayer *)parent)->attachPointsWorld[3]);
		TransformVertex(&this->position.x, origin);
		this->prevPosition_MAYBE = this->position;
		this->launchPosition_MAYBE = this->position;
		PopMatrix();
		this->velocity = ((CPlayer *)parent)->moveVector;
		if (*(int *)&this->velocity.x == -0x400000) {
			this->velocity.x = 0.0f;
		}
		if (*(int *)&this->velocity.y == -0x400000) {
			this->velocity.y = 0.0f;
		}
		if (*(int *)&this->velocity.z == -0x400000) {
			this->velocity.z = 0.0f;
		}
		vInverse(&this->velocity, &this->velocity);
		this->velocity.x = this->velocity.x + (Sin((int)(this->throwAngle * 182.04444885f)) + 0.5f);
		this->velocity.y = Cos((int)(this->throwAngle * 182.04444885f)) * 0.5f;
		this->velocity.z = this->velocity.z + (Sin((int)(this->throwAngle * 182.04444885f)) + 0.5f);
		vNormalized(&this->velocity, &this->velocity);
	} else {
		this->state = 6;
	}
}

// Address: 0x00101370
// Status: matching
// Type 0: state 0 sets the turning speed; 3 advances t (0.0167 per frame, 60 frames) while
// the model turns and grows; 6 deletes.
void CFlyingModel::MoveAlongCurve() {
	switch (this->state) {
	case 6:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	case 3:
		this->t += (1.0f / 60.0f) * g_step;
		if (this->t >= 1.0f) {
			this->t = 1.0f;
			this->state = 6;
		}
		this->angle += TickWhole(TickRest(this, 0), (float)this->speed);
		this->scale[0] = this->t + 1.0f;
		this->scale[1] = this->t + 1.0f;
		this->scale[2] = this->t + 1.0f;
		break;
	case 0:
		this->speed = 0x1555;
		break;
	}
}

// Address: 0x00101410
// Status: matching
// Type 1: 0 and 1 count 39 frames, 3 moves the model by its velocity (gravity 0.1 per frame,
// not faster than its radius) and turns it, 5 fades out, 6 deletes.
void CFlyingModel::UpdateLaunch() {
	switch (this->state) {
	case 0:
		this->alive = 3;
		this->flags = 0;
		this->counter = 0;
		this->state = 1;
	case 1:
		this->alive = 3;   // alive by this Exec0, whichever tick's Exec1 asks (see Seen)
		if (g_frame) {
			this->counter++;
			if (this->counter >= 39.0) {
				this->counter = 0;
				this->flags |= 0x80000000;
				this->LaunchFromTarget();
				this->state = 3;
			}
		}
		break;
	case 3: {
		this->position.x += this->velocity.x * g_step;
		this->position.y += this->velocity.y * g_step;
		this->position.z += this->velocity.z * g_step;
		this->velocity.y -= 0.1f * g_step;
		float fall = -this->radius;
		if (this->velocity.y < fall) {
			this->velocity.y = fall;
		}
		float turnX = rint(this->velocity.z) * 5.0f;
		this->rotation[0] += TickWhole(TickRest(this, 1), turnX * 182.04444885f);
		float turnZ = rint(this->velocity.x) * -5.0f;
		this->rotation[2] += TickWhole(TickRest(this, 2), turnZ * 182.04444885f);
		this->prevPosition_MAYBE = this->position;
		break;
	}
	case 5:
		this->alpha -= (1.0f / 30.0f) * g_step;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
			this->state = 6;
		}
		break;
	case 6:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x001015E0
// Status: matching
// Type 1: ends when Exec0 did not run since the last Exec1.
void CFlyingModel::CheckAlive() {
	if (!Seen(this->alive)) {
		this->state = 6;
	}
	SeenFrameEnd(&this->alive);
}

// Address: 0x00101600
// Status: matching
// point is the aligned local: the cosine and sine of the throw are a pair that
// shares its place, and the 16 bytes above them are the padding of that
// alignment. screen belongs to the whole function, so point does not share its
// place instead.
// Type 0 draws (passes 0, 3, 5 and 8) the model at the point of the curve that starts at
// the camera target of the owner's player on the screen and ends at the place of the
// table by player and camera count; passes 2 and 7 sort it in front. The owner must show
// the model (bit 0x400000 of its word at 0x16AC).
void CFlyingModel::DrawCurve(unsigned phase) {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	if (owner->partFlags & 0x400000) {
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(owner->cameraId);
		float origin[3];
		float screen[2];
		origin[0] = 0.0f;
		origin[1] = 0.0f;
		origin[2] = 0.0f;
		switch (phase) {
		case 0:
		case 3:
		case 5:
		case 8:
			switch (this->state) {
			case 0: {
				CActBase * parent = g_lpActMan->GetAction(owner->cameraId)->m_lpParent;
				if (parent == NULL) {
					this->state = 6;
					return;
				}
				PushIdentityMatrix();
				g_pMGameGLInterface->SetProjection(camera->finalFov, 1.0f, 4000.0f);
				LookAt(camera->cameraPosition, camera->cameraTarget, camera->cameraRoll);
				SetTranslateTransformedCoord((float *)&((CPlayer *)parent)->attachPointsWorld[3]);
				TransformVertex(&this->position.x, origin);
				g_pMGameGLInterface->projectHomogeneous(screen, &this->position);
				PopMatrix();
				g_pMGameGLInterface->SetProjection(0x222, 1.0f, 4000.0f);
				float dir[2];
				dir[0] = Cos((int)(this->throwAngle * 182.04444885f)) * 50.0f;
				dir[1] = Sin((int)(this->throwAngle * 182.04444885f)) * 50.0f;
				this->points[0].x = screen[0] + g_curveOffsets[this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4][0];
				this->points[0].y = screen[1] + g_curveOffsets[this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4][1];
				this->points[0].z = 80.0f;
				this->points[1].x = dir[0] + g_curveOffsets[this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4][2];
				this->points[1].y = dir[1] + g_curveOffsets[this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4][3];
				this->points[1].z = 100.0f;
				this->points[2].x = dir[0] + g_curveOffsets[this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4][4];
				this->points[2].y = dir[1] + g_curveOffsets[this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4][5];
				this->points[2].z = 80.0f;
				this->points[3].x = dir[0] + g_curveOffsets[this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4][6];
				this->points[3].y = dir[1] + g_curveOffsets[this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4][7];
				this->points[3].z = 0.0f;
				if (MakeCubicCurve(this->points, 0x10, 4, &this->curve) < 0) {
					this->state = 6;
					return;
				}
				this->state = 3;
			}
			case 3:
				if (this->model != NULL) {
					__declspec(align(16)) D3DVECTOR4 point;
					float matrix[16];
					this->curve->GetPoint(&point, this->t);
					g_pMGameGLInterface->SetProjection(0x2AAA, 1.0f, 4000.0f);
					PushIdentityMatrix();
					SetTranslateTransformedCoord(&this->offset.x);
					origin[0] = point.x * 0.1f;
					origin[2] = point.z;
					origin[1] = point.y * -0.1f;
					SetTranslateTransformedCoord(origin);
					SetTranslateTransformedCoord(&this->model->meshes->sphere.x);
					RotateX(this->angle);
					TranslateTransformed(&this->model->meshes->sphere.x);
					ScaleCoord(this->scale);
					StoreMatrix(matrix);
					owner->AddModel(this->model, matrix, 0, -23.0f, -1);
					if (this->model2 != NULL) {
						owner->AddModel(this->model2, matrix, 0, -23.0f, -1);
					}
					g_pMGameGLInterface->SetProjection(0x222, 1.0f, 4000.0f);
					PopMatrix();
				}
			}
			break;
		case 2:
		case 7:
			this->m_fZ = 0.9f;
			break;
		}
	}
}

// Address: 0x00101A70
// Status: matching
// Type 1 draws the model at its position once it has been placed (passes 0, 3, 5 and 8),
// fading it by alpha; passes 2 and 7 find the matrix and the depth of the model.
void CFlyingModel::DrawLaunch(unsigned phase) {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	if (owner->partFlags & 0x200000) {
		switch (phase) {
		case 0:
		case 3:
		case 5:
		case 8:
			if ((this->flags & 0x80000000) && this->alpha > 0.0f && this->model != NULL) {
				PushMatrix();
				LoadMatrix(this->matrix);
				if (this->alpha < 1.0f) {
					this->model->alphaOverride = this->alpha;
				}
				this->model->Draw(this->animation, this->animFrame);
				if (this->alpha < 1.0f) {
					this->model->alphaOverride = 1.0f;
				}
				PopMatrix();
			}
			break;
		case 2:
		case 7:
			PushMatrix();
			SetTranslateTransformedCoord(&this->position.x);
			RotateCoord(this->rotation, 0);
			ScaleCoord(this->scale);
			StoreMatrix(this->matrix);
			if ((UINT)TestModelVisible(this->model, &this->depth) <= 1) {
				this->alive |= 1;
			}
			PopMatrix();
			this->m_fZ = this->depth;
			break;
		}
	}
}

// 0x00101BC0 is the scalar deleting destructor (slot 0), generated here.

// Address: 0x00101BC0
// Status: matching
// CFlyingModel::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x0021FFB8
float g_curveOffsets[20][8] = { { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 50.0f, 0.0f, 450.0f, 200.0f, 600.0f, 140.0f, 300.0f, 130.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 200.0f, 0.0f, 450.0f, 200.0f, 600.0f, 140.0f, 300.0f, 100.0f }, { -100.0f, 0.0f, 500.0f, 200.0f, 550.0f, 140.0f, 300.0f, 130.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 240.0f, 150.0f, 450.0f, 300.0f, 600.0f, 200.0f, 300.0f, 180.0f }, { -100.0f, 150.0f, 500.0f, 300.0f, 550.0f, 200.0f, 300.0f, 180.0f }, { 240.0f, -50.0f, 500.0f, 300.0f, 600.0f, 200.0f, 300.0f, 180.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 240.0f, 150.0f, 450.0f, 300.0f, 600.0f, 200.0f, 300.0f, 180.0f }, { -100.0f, 150.0f, 500.0f, 300.0f, 550.0f, 200.0f, 300.0f, 180.0f }, { 240.0f, -50.0f, 500.0f, 300.0f, 600.0f, 200.0f, 300.0f, 180.0f }, { -100.0f, -50.0f, 500.0f, 300.0f, 550.0f, 200.0f, 300.0f, 180.0f } };

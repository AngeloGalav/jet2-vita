/* JSRF Decompilation: JSRF/Input/CPlayerInput.cpp
Object 0x000A6110-0x000A8298: the player state action
CPlayerInput. The end (0x000A8298, the jump table of Exec0Default) holds.

Order. The file is written constructor, destructor, the route functions and
Exec0Default, each ahead of what it calls, then the helpers. The helpers and
the destructor come out first; the constructor (it calls StartMemberState), the
scalar deleting destructor behind it and the functions that call helpers
follow in source order.
*/

#include <string.h>
#include "../Event/PlayerCameraModes.hpp"
#include "PadHost.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"
#include "../Player/PlayerTick.hpp"

// port: a race session's racers (Mission/NetSession.cpp, host/net.cpp)
struct NetSessionInput { WORD stickAngle, stickMagnitude; BYTE buttons, flags; signed char rightX, rightY; };
extern "C" int HostRaceTick(void);   // host/online.cpp
extern "C" int HostRaceGo(void);
int NetSessionRacer(const CPlayerInput * input);   // which racer of the session this is, -1 none
int NetSessionMine();                              // this machine's own racer, -1 none
int NetSessionComputer(int racer);
extern "C" void HostRaceSample(const NetSessionInput * input);
extern "C" int  HostRaceInput(int racer, NetSessionInput * input);

// Evaluates x twice, as the original does (EnterMode7 calls AngleDiff
// again for the result)
#define ABS(x) ((x) < 0 ? -(x) : (x))

// Vector copies go through pointers (the original forms both addresses
// first, then copies the three components)
inline void CopyVector(D3DVECTOR * dst, D3DVECTOR * src) {
	*dst = *src;
}

extern int g_searchNodeCount;
extern "C" int HostFreeCam(void);   // host/input.cpp

// Address: 0x000A6980
// Status: matching
CPlayerInput::CPlayerInput(CActBase * lpParent, eACTID ActID, eFLAGLIST Flags, PlayerSetup * slot) :
	CActBase(lpParent, ActID, (eACTFLAG)Flags) {
	this->playerMember = slot->member;
	if (slot->screenIndex_MAYBE != 4) {
		this->cameraActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_PLAYERCAMERA_MIN, eACTID_PLAYERCAMERA_MAX);
	} else {
		this->cameraActID = eACTID_NOTINDEXED;
	}
	slot->cameraActID = this->cameraActID;
	this->childActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_PLAYER_MIN, eACTID_PLAYER_MAX);
	new CPlayer(this, this->childActID, (eACTFLAG)Flags, slot);
	this->state = slot->member->state;
	this->controller = slot->controller;
	this->cutsceneActive_MAYBE = 0;
	this->controllerIndex = slot->controllerIndex;
	this->team = slot->team;
	this->inputSkipped_MAYBE = FALSE;
	this->route = NULL;
	this->routeEntry = NULL;
	this->sectionRegion = NULL;
	this->pathGraph = -1;
	this->pathFirstNode = -1;
	this->followedPlayer = -1;
	this->willPlayVictoryDance = slot->willPlayVictoryDance;
	this->StartMemberState(slot->member);
	this->dialogueAnimation = g_lpActMan->GetGlobal((eGLOBAL)(this->controllerIndex + eGLOBAL_SOMETHINGPERCONTROLLER_BASE));
	this->freeStickAngle = 0;
	this->latestStickAngle = 0;
	this->previousStickAngle = 0;
	this->keepYawFrames = 0;
	TickRateConvert(*(const void * const *)this);
}

// Address: 0x000A6110
// Status: matching
// Ends a recording (state 2) with the last-record bit and frees the
// handle of g_routeSectionManager.
CPlayerInput::~CPlayerInput() {
	switch (this->state) {
	case 2:
		this->record->frames |= 0x8000;
		break;
	}
	if (this->sectionRegion != NULL) {
		g_routeSectionManager.RemoveRegion(this->sectionRegion);
		this->sectionRegion = NULL;
	}
}

// Address: 0x000A6B10
// Status: matching
// Restarts the state with the member of the slot.
void CPlayerInput::RestartFromSlot(PlayerSetup * slot) {
	this->playerMember = slot->member;
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player != NULL) {
		this->state = slot->member->state;
		this->record = (InputRecord *)slot->member->inputRecord;
		this->willPlayVictoryDance = slot->willPlayVictoryDance;
		player->ResetAtStart(slot->member, this->willPlayVictoryDance);
		this->StartMemberState(slot->member);
	}
}

// Address: 0x000A6B70
// Status: matching
// Whether the current path still leads to the target: its goal is still in
// the last node and the player is on the path. Otherwise the path is
// dropped.
BOOL CPlayerInput::IsPathStillValid(RouteTarget * target) {
	if (this->pathGraph >= 0) {
		switch (target->goalKind) {
		case 2:
			if (this->followedPlayer >= 0) {
				CPlayerInput * other = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(this->followedPlayer + eACTID_SOMEPLAYERSTATE_MIN));
				if (other != NULL) {
					CPlayer * player = (CPlayer *)g_lpActMan->GetAction(other->childActID);
					if (player != NULL && this->pathGraph >= 0) {
						PathGraph * graph = &target->graphs[this->pathGraph];
						if (someVecsDirectionCheck(&player->position, (D3DVECTOR *)&graph->nodes[this->pathFirstNode]) && this->IsOnPath(graph)) {
							this->pathGoal = player->position;
							return TRUE;
						}
					}
				}
			}
			break;
		case 1: {
			int index;
			int team;
			if (g_CarriedBall.GetCarrier(&index, &team) && this->followedPlayer >= 0 && index == this->followedPlayer) {
				CPlayerInput * other = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(this->followedPlayer + eACTID_SOMEPLAYERSTATE_MIN));
				if (other != NULL) {
					CPlayer * player = (CPlayer *)g_lpActMan->GetAction(other->childActID);
					if (player != NULL) {
						PathGraph * graph = &target->graphs[this->pathGraph];
						if (someVecsDirectionCheck(&player->position, (D3DVECTOR *)&graph->nodes[this->pathFirstNode]) && this->IsOnPath(graph)) {
							this->pathGoal = player->position;
							return TRUE;
						}
					}
				}
			}
			break;
		}
		case 0: {
			D3DVECTOR goal;
			if (g_CarriedBall.GetPosition(&goal) && this->pathGraph < target->graphCount) {
				PathGraph * graph = &target->graphs[this->pathGraph];
				if (someVecsDirectionCheck(&goal, (D3DVECTOR *)&graph->nodes[this->pathFirstNode]) && this->IsOnPath(graph)) {
					this->pathGoal = goal;
					return TRUE;
				}
			}
			break;
		}
		}
	}
	this->pathGraph = -1;
	this->pathFirstNode = -1;
	this->followedPlayer = -1;
	return FALSE;
}

// Address: 0x000A6DC0
// Status: matching
// Searches the graphs of the target for the shortest path from the
// player's node to a goal node that contains to.
BOOL CPlayerInput::FindPath(RouteTarget * target, D3DVECTOR * from, D3DVECTOR * to) {
	UINT path[0x200];
	float best;
	this->pathNodeCount = 0;
	this->bestPathLength = 100000.0f;
	this->pathGraph = -1;
	this->remainingLengths = (float *)&g_scratchPad;
	BOOL found = FALSE;
	for (UINT g = 0; g < target->graphCount; g++) {
		PathGraph * graph = &target->graphs[g];
		if (!this->IsInGoalNode(graph) || !this->IsSectionBlocked(graph->sectionIndices, graph->sectionCount)) {
			continue;
		}
		for (UINT i = 0; i < graph->nodeCount; i++) {
			this->remainingLengths[i] = -1.0f;
		}
		for (UINT n = 0; n < graph->nodeCount; n++) {
			PathNode * node = graph->nodes + n;
			if (node->kind == 0 && someVecsDirectionCheck(to, (D3DVECTOR *)(graph->nodes + n))) {
				path[0] = n;
				if (this->SearchGraph(graph, &graph->nodes[n], from, path, 1, 0.0f, to, &best, g)) {
					found = TRUE;
				}
			}
		}
	}
	return found;
}
// Address: 0x000A6F20
// Status: matching
// Finds a path to the target when there is none: to the point of
// g_CarriedBall (0), its player (1) or a random player of another team (2).
BOOL CPlayerInput::FindPathToTarget(RouteTarget * target) {
	UINT order[32];
	if (this->pathGraph < 0) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
		if (player != NULL) {
			D3DVECTOR from = player->position;
			switch (target->goalKind) {
			case 2: {
				UINT i;
				for (i = 0; i < 32; i++) {
					order[i] = i;
				}
				for (i = 0; i < 32; i++) {
					UINT j = (Random() >> 8) & 0x1F;
					UINT other = order[i];
					order[i] = order[j];
					order[j] = other;
				}
				for (i = 0; i < 32; i++) {
					CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(order[i] + eACTID_SOMEPLAYERSTATE_MIN));
					if (state != NULL && state->controllerIndex != this->controllerIndex && state->team != this->team) {
						CPlayer * other = (CPlayer *)g_lpActMan->GetAction(state->childActID);
						if (other != NULL) {
							g_searchNodeCount = 0;
							if (this->FindPath(target, &from, &other->position)) {
								this->followedPlayer = order[i];
								this->pathGoal = other->position;
								return TRUE;
							}
						}
					}
				}
				break;
			}
			case 1: {
				int index;
				int team;
				if (g_CarriedBall.GetCarrier(&index, &team) && index != this->controllerIndex && team != this->team) {
					CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(index + eACTID_SOMEPLAYERSTATE_MIN));
					if (state != NULL) {
						CPlayer * other = (CPlayer *)g_lpActMan->GetAction(state->childActID);
						if (other != NULL && this->FindPath(target, &from, &other->position)) {
							this->followedPlayer = index;
							this->pathGoal = other->position;
							return TRUE;
						}
					}
				}
				break;
			}
			case 0: {
				D3DVECTOR goal;
				if (g_CarriedBall.GetPosition(&goal) && this->FindPath(target, &from, &goal)) {
					this->pathGoal = goal;
					return TRUE;
				}
				break;
			}
			}
		}
	}
	return FALSE;
}

// Address: 0x000A71A0
// Status: matching
// Input of a computer player: keeps or picks the route entry, then steers
// to the next node of the path (entry type 1) or along the nodes of the
// condition graph (type 0).
// The kept entry is dropped once, through a `keep` flag set in either case, and an end node of the type 0 loop goes
// to the drop behind the loop: one store of routeEntry each where the original merges two.
void CPlayerInput::FillComputerInput(InputRecord * input) {
	input->stickAngle = 0;
	input->stickMagnitude = 0;
	input->buttons = 0;
	input->frames = 1;
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player == NULL) {
		return;
	}
	if (this->routeEntry != NULL) {
		BOOL keep = TRUE;
		switch (this->routeEntry->type) {
		case 1:
			if (!this->IsPathStillValid((RouteTarget *)this->routeEntry->content)) {
				keep = FALSE;
			}
			break;
		case 0:
			if (!this->IsConditionMet((PathGraph *)this->routeEntry->content)) {
				keep = FALSE;
			}
			break;
		}
		if (!keep) {
			this->routeEntry = NULL;
		}
	}
	if (this->routeEntry == NULL && this->route != NULL) {
		for (UINT i = 0; i < this->route->entryCount; i++) {
			if (this->routeEntry != NULL) {
				break;
			}
			switch (this->route->entries[i].type) {
			case 1:
				if (this->FindPathToTarget((RouteTarget *)this->route->entries[i].content)) {
					this->routeEntry = &this->route->entries[i];
				}
				break;
			case 0:
				if (this->IsConditionMet((PathGraph *)this->route->entries[i].content)) {
					PathGraph * graph = (PathGraph *)this->route->entries[i].content;
					if (this->IsInGoalNode(graph) && this->IsSectionBlocked(graph->sectionIndices, graph->sectionCount)) {
						this->routeEntry = &this->route->entries[i];
					}
				}
				break;
			}
		}
	}
	if (this->routeEntry == NULL) {
		return;
	}
	switch (this->routeEntry->type) {
	case 1: {
		RouteTarget * target = (RouteTarget *)this->routeEntry->content;
		PathGraph * graph = &target->graphs[this->pathGraph];
		for (int k = 0; k < this->pathNodeCount; k++) {
			PathNode * node = &graph->nodes[this->pathNodes[k]];
			if (someVecsDirectionCheck(&player->position, (D3DVECTOR *)node)) {
				if (this->pathFirstNode == this->pathNodes[k] && node->kind == 0) {
					input->stickAngle = xyToAngle(this->pathGoal.x - player->position.x, this->pathGoal.z - player->position.z);
					input->stickMagnitude = (int)(node->stickMagnitude * 65535.0f);
					this->nodeFlags = node->flags;
				} else {
					switch (node->kind) {
					case 2:
						this->routeEntry = NULL;
						break;
					case 1:
						input->stickAngle = xyToAngle(node->position.x - player->position.x, node->position.z - player->position.z);
						input->stickMagnitude = (int)(node->stickMagnitude * 65535.0f);
						switch (player->movementState) {
						case MOVESTATE_SKATE:
							if (!(player->frameCounter & 1)) {
								break;
							}
						default:
							input->buttons |= 1;
						}
						this->nodeFlags = node->flags;
						break;
					case 0:
						input->stickAngle = xyToAngle(node->position.x - player->position.x, node->position.z - player->position.z);
						input->stickMagnitude = (int)(node->stickMagnitude * 65535.0f);
						this->nodeFlags = node->flags;
						break;
					}
				}
				break;
			}
		}
		for (UINT n = 0; n < graph->nodeCount; n++) {
			if (someVecsDirectionCheck(&player->position, (D3DVECTOR *)&graph->nodes[n])) {
				PathNode * node = &graph->nodes[n];
				if (this->IsSectionBlocked(node->sectionIndices, node->sectionCount) && node->kind == 3) {
					input->buttons |= 2;
					return;
				}
			}
		}
		break;
	}
	case 0: {
		PathGraph * graph = (PathGraph *)this->routeEntry->content;
		for (UINT n = 0; n < graph->nodeCount; n++) {
			PathNode * node = &graph->nodes[n];
			if (!someVecsDirectionCheck(&player->position, (D3DVECTOR *)node)) {
				continue;
			}
			switch (node->kind) {
			case 1:
				input->stickAngle = xyToAngle(node->position.x - player->position.x, node->position.z - player->position.z);
				input->stickMagnitude = (int)(node->stickMagnitude * 65535.0f);
				switch (player->movementState) {
				case MOVESTATE_SKATE:
					if (!(player->frameCounter & 1)) {
						break;
					}
				default:
					input->buttons |= 1;
				}
				this->nodeFlags = node->flags;
				break;
			case 0:
				input->stickAngle = xyToAngle(node->position.x - player->position.x, node->position.z - player->position.z);
				input->stickMagnitude = (int)(node->stickMagnitude * 65535.0f);
				this->nodeFlags = node->flags;
				break;
			case 2:
				goto drop;
			default:
				continue;
			}
			for (UINT m = 0; m < graph->nodeCount; m++) {
				PathNode * button = &graph->nodes[m];
				if (button->kind == 3 && someVecsDirectionCheck(&player->position, (D3DVECTOR *)button) && this->IsSectionBlocked(button->sectionIndices, button->sectionCount)) {
					input->buttons |= 2;
					return;
				}
			}
			return;
		}
	drop:
		this->routeEntry = NULL;
		break;
	}
	}
}

// Address: 0x000A76E0
// Status: matching
// Reads the input of the frame (pad, autoskate, computer route, replay)
// by state, records or replays it, and hands it to the player: the stick
// angle and magnitude, the buttons and the newly pressed buttons.
void CPlayerInput::Exec0Default() {
	// Between the 60 Hz frames only the pad of a player in play is read again; the cutscenes, the routes, the
	// recordings and the replays wait for the frame, and the presses of the last one are gone
	// A frame whose input is skipped (inputSkipped_MAYBE, cleared at the end of the 60 Hz tick that obeys it) is skipped
	// in all its ticks: read again on the ticks between, the stick came and went and came, a flick nobody made
	CPlayer * skipper = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (g_tick60 && skipper != NULL) {
		PlayerTickOf(skipper)->inputSkipped = this->inputSkipped_MAYBE;
	}
	// port: a racer of a race session whom the game skated somewhere itself (through a teleporter, states 3 and 5)
	// and then left to its pad (state 0) is the session's again
	if (this->state == 0 && NetSessionRacer(this) >= 0) {
		this->state = 14;
	}
	// port: a racer of a race session (state 14, below) has an input every tick, as a pad's player has
	if (!g_tick60 && ((this->state != 0 && this->state != 14) || (this->controller == -1 && this->state != 14) || this->cutsceneActive_MAYBE != 0 || this->inputSkipped_MAYBE != 0
		|| (skipper != NULL && PlayerTickOf(skipper)->inputSkipped))) {
		this->someButtonOrStateMask &= ~0xFF0000;
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
		if (player != NULL) {
			PlayerTickPresses(player, 0);
		}
		return;
	}
	InputRecord input;
	memset(&input, 0, sizeof(input));
	this->nodeFlags = 0;
	this->someButtonOrStateMask = 0;
	this->rightStickY = 0.0f;
	this->rightStickX = 0.0f;
	input.buttons = 0;
	if (this->cutsceneActive_MAYBE != 0) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
		if (player != NULL && player->cameraMode != 0 && g_lpActMan->GetGlobal((eGLOBAL)436) == 0) {
			this->cutsceneActive_MAYBE = 0;
			player->NextState(0);
		}
	} else {
		int animation = g_tick60 ? g_lpActMan->GetGlobal((eGLOBAL)(this->controllerIndex + 237)) : -1;
		if (animation >= 0) {
			this->cutsceneActive_MAYBE = 1;
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
			if (player != NULL) {
				player->ResetMovementState();
			}
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
			if (camera != NULL) {
				camera->animationIndex = animation;
			}
			g_lpActMan->SetGlobal((eGLOBAL)(this->controllerIndex + 237), -1);
		} else if (g_tick60 && g_lpActMan->GetGlobal((eGLOBAL)436)) {
			this->cutsceneActive_MAYBE = 1;
		}
		if (this->cutsceneActive_MAYBE == 0 && this->inputSkipped_MAYBE == 0) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
			if (g_tick60 && player != NULL && player->teleporterMember != NULL && player->teleporterMember->crossed != 0 && player->teleported == 0) {
				CopyVector(&this->autoskateTarget, &player->teleporterMember->end);
				this->playerMember->startPosMaybe.x = player->teleporterMember->start.x;
				this->playerMember->startPosMaybe.y = player->teleporterMember->start.y;
				this->playerMember->startPosMaybe.z = player->teleporterMember->start.z;
				this->playerMember->startAngleX = 0;
				this->playerMember->startAngleMaybe = xyToAngle(this->autoskateTarget.x - this->playerMember->startPosMaybe.x, this->autoskateTarget.z - this->playerMember->startPosMaybe.z);
				this->playerMember->startAngleZ = 0;
				player->ResetAtStart(this->playerMember, this->willPlayVictoryDance);
				player->teleported = 1;
				player->teleportCameraPosition = player->teleporterMember->cameraPosition;
				this->state = 5;
			}
			switch (this->state) {
			case 14:
				// port: a racer of a race session (Mission/NetSession.cpp). Every machine of the session gives each
				// racer the same input in the same tick: the stick as a direction in the world, how far it is pushed,
				// the buttons, the lock-on's press and the right stick. This machine's own racer is read as a pad's
				// player is, below, with its own camera; what was read is the session's to send (after this switch),
				// and what the racer is given is what the session has for this tick, its own of a few ticks ago.
				if (NetSessionMine() != NetSessionRacer(this)) {
					break;
				}
			case 0:
			case 2:
				if (this->controller != -1) {
					PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
					CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
					UINT pad = someControllerMapping[this->controller];
					if (player != NULL && camera != NULL) {
						if (camera->hasKeptYaw != 0) {
							if (this->keepYawFrames > 0) {
								if (g_tick60 && --this->keepYawFrames == 0) {
									camera->hasKeptYaw = 0;
								}
							} else {
								int angle = g_inputs[pad].lStickAngle + camera->keptYaw;
								if (ABS(AngleDiff(angle, this->freeStickAngle)) > 0xE38) {
									this->keepYawFrames = 6;
								}
							}
							if (ABS(AngleDiff(camera->keptYaw, camera->viewYaw)) < 0xE38) {
								camera->hasKeptYaw = 0;
							}
							if (g_inputs[pad].lStickMagnitude == 0.0f) {
								camera->hasKeptYaw = 0;
							}
							input.stickAngle = (WORD)this->previousStickAngle;
						} else {
							int viewYaw = camera->viewYaw;
							int angle = g_inputs[pad].lStickAngle + viewYaw;
							int turn = AngleDiff(viewYaw, angle);
							if (ABS(turn) < 0x2AAA) {
								float t = turn * (1.0f / 10922.0f);
								t = t < 0.0f ? -(t * t) : t * t;
								input.stickAngle = (WORD)viewYaw - (WORD)(int)(t * -10922.0f);
							} else {
								input.stickAngle = (WORD)angle;
							}
							this->freeStickAngle = angle;
							this->previousStickAngle = this->latestStickAngle;
							this->latestStickAngle = angle;
							this->keepYawFrames = 0;
						}
					}
					if (g_inputs[pad].lStickMagnitude == 0.0f) {
						input.stickAngle = 0;
					}
					input.stickMagnitude = (WORD)(int)(g_inputs[pad].lStickMagnitude * 65535.0f);
					UINT held = g_inputs[pad].heldButtonMask;
					input.buttons = 0;
					input.frames = 1;
					if (held & 4) {
						input.buttons = 1;
					}
					if (held & 8) {
						input.buttons |= 2;
					}
					if (held & 0x20) {
						input.buttons |= 0x10;
					}
					if (held & 0x40) {
						input.buttons |= 8;
					}
					if (held & 0x200) {
						input.buttons |= 4;
					}
					if (held & 0x400) {
						input.buttons |= 0x20;
					}
					if (g_inputs[pad].pressedButtonMask & 0x100) {
						this->someButtonOrStateMask |= 0x400000;
					}
					// Dead zone of the right stick: 0 below 0.25, 1 above 0.7,
					// linear between
					float x = g_inputs[pad].rStickX2;
					if (x > 0.0f) {
						if (x < 0.25f) {
							x = 0.0f;
						} else if (x > 0.7f) {
							x = 1.0f;
						} else {
							x = (x - 0.25f) * 2.22222233f;
						}
					} else if (x < 0.0f) {
						if (x > -0.25f) {
							x = 0.0f;
						} else if (x < -0.7f) {
							x = -1.0f;
						} else {
							x = (x + 0.25f) * 2.22222233f;
						}
					}
					this->rightStickX = x;
					float y = g_inputs[pad].rStickY1;
					if (y > 0.0f) {
						if (y < 0.25f) {
							y = 0.0f;
						} else if (y > 0.7f) {
							y = 1.0f;
						} else {
							y = (y - 0.25f) * 2.22222233f;
						}
					} else if (y < 0.0f) {
						if (y > -0.25f) {
							y = 0.0f;
						} else if (y < -0.7f) {
							y = -1.0f;
						} else {
							y = (y + 0.25f) * 2.22222233f;
						}
					}
					this->rightStickY = y;
				}
				break;
			case 3: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL) {
					if (vDist(&this->autoskateTarget, &player->position) < 5.0f) {
						this->state = 0;
					}
					input.stickAngle = xyToAngle(this->autoskateTarget.x - player->position.x, this->autoskateTarget.z - player->position.z);
					input.stickMagnitude = 0xFFFF;
					input.buttons = 0;
					input.frames = 1;
				}
				break;
			}
			case 5: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL) {
					if (vDist(&this->autoskateTarget, &player->position) < 5.0f) {
						this->state = 0;
						player->teleported = 0;
					}
					input.stickAngle = xyToAngle(this->autoskateTarget.x - player->position.x, this->autoskateTarget.z - player->position.z);
					input.stickMagnitude = 0xFFFF;
					input.buttons = 0;
					input.frames = 1;
				}
				break;
			}
			case 4:
				this->FillComputerInput(&input);
				break;
			case 10: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL && player->movementState != 20) {
					player->victory();
				}
				break;
			}
			case 11: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL && player->movementState != 21) {
					player->die(22);
				}
				break;
			}
			case 12: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL && player->movementState != 22) {
					player->lose();
				}
				break;
			}
			case 7: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL && player->movementState != 23) {
					player->talk();
				}
				break;
			}
			case 8: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL && player->movementState != 24) {
					player->EnterTalkWait_MAYBE(0);
				}
				break;
			}
			case 9: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL && player->movementState != 25) {
					player->EnterTalkTurn_MAYBE();
				}
				break;
			}
			case 13: {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
				if (player != NULL && player->movementState != MOVESTATE_EVENT) {
					player->EnterEvent();
				}
				break;
			}
			}
		}
	}
	if (this->state == 14) {
		NetSessionInput record;
		int racer = NetSessionRacer(this);
		if (racer == NetSessionMine()) {
			// JSRF_TEST_AI=1 (a test): this machine's racer is skated by the game's own racers' reckoning, not its pad
			static const char * ai = getenv("JSRF_TEST_AI");
			if (ai != NULL) {
				memset(&input, 0, sizeof input);
				if (HostRaceTick() >= HostRaceGo()) this->FillComputerInput(&input);   // (held on the line until the race's tick, as a pad is)
			}
			record.stickAngle = input.stickAngle;
			record.stickMagnitude = input.stickMagnitude;
			record.buttons = (BYTE)input.buttons;
			record.flags = (this->someButtonOrStateMask & 0x400000) ? 1 : 0;
			record.rightX = (signed char)(this->rightStickX * 127.0f);
			record.rightY = (signed char)(this->rightStickY * 127.0f);
			HostRaceSample(&record);
		}
		if (NetSessionComputer(racer)) {
			// one of the game's own racers: the game's computer skates it, from what the game is in every machine
			memset(&input, 0, sizeof input);
			if (HostRaceTick() >= HostRaceGo()) this->FillComputerInput(&input);
		} else {
			memset(&record, 0, sizeof record);
			HostRaceInput(racer, &record);
			memset(&input, 0, sizeof input);
			input.frames = 1;
			input.stickAngle = record.stickAngle;
			input.stickMagnitude = record.stickMagnitude;
			input.buttons = record.buttons;
			this->someButtonOrStateMask = (record.flags & 1) ? 0x400000 : 0;
			this->rightStickX = (float)record.rightX * (1.0f / 127.0f);
			this->rightStickY = (float)record.rightY * (1.0f / 127.0f);
		}
	}
	switch (this->state) {
	default: {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
		if (player != NULL) {
			player->restoreStats(FALSE);
		}
		break;
	}
	case 2: {
		if (this->atRecordStart) {
			*this->record = input;
			this->recordFramesLeft = 1;
			this->record->frames = (WORD)this->recordFramesLeft;
			this->atRecordStart = FALSE;
		} else if (this->record->stickAngle == input.stickAngle && this->record->stickMagnitude == input.stickMagnitude
			&& this->record->buttons == input.buttons && this->record->frames < 0x7FFF) {
			this->record->frames = (this->record->frames & 0x7FFF) + 1;
		} else {
			this->record++;
			this->recordFramesLeft++;
			this->playerMember->recordOffset += sizeof(InputRecord);
			*this->record = input;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
		if (player != NULL) {
			player->restoreStats(TRUE);
		}
		break;
	}
	case 1: {
		if (this->atRecordStart) {
			this->recordFramesLeft = this->record->frames & ~0x8000;
			input = *this->record;
			this->atRecordStart = FALSE;
		} else if (--this->recordFramesLeft == 0) {
			if (this->record->frames & 0x8000) {
				UINT sequence = g_lpActMan->GetGlobal((eGLOBAL)11);
				if (sequence >= 2 && sequence <= 3) {
					this->SetDelete(this);
					this->SetDeleteChild(this->m_lpChild);
				} else {
					this->state = 6;
				}
			} else {
				this->record++;
				this->recordFramesLeft = this->record->frames & ~0x8000;
				input = *this->record;
			}
		} else {
			input = *this->record;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
		if (player != NULL) {
			player->restoreStats(TRUE);
		}
		break;
	}
	}
	if (HostFreeCam()) {   // port: the free camera has the pad
		input.stickMagnitude = 0;
		input.buttons = 0;
	}
	this->stickAngle = input.stickAngle;
	this->stickMagnitude = (int)input.stickMagnitude * 1.52590219e-05f;
	this->someButtonOrStateMask |= input.buttons;
	UINT pressed = ~this->lastInput.buttons & input.buttons;
	if (pressed & 1) {
		this->someButtonOrStateMask |= 0x10000;
	}
	if (pressed & 2) {
		this->someButtonOrStateMask |= 0x20000;
	}
	if (pressed & 8) {
		this->someButtonOrStateMask |= 0x80000;
	}
	if (pressed & 0x10) {
		this->someButtonOrStateMask |= 0x100000;
	}
	if (pressed & 4) {
		this->someButtonOrStateMask |= 0x40000;
	}
	if (pressed & 0x20) {
		this->someButtonOrStateMask |= 0x200000;
	}
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player != NULL) {
		// the presses for what the player does on the 60 Hz frames alone (PlayerTick.hpp)
		PlayerTickPresses(player, this->someButtonOrStateMask);
	}
	if (player != NULL && g_tick60) {
		this->playerMember->state = 0;
		this->playerMember->startFlags_MAYBE = 0;
		this->playerMember->startSpeed = player->speedForwards;
		switch (player->movementState) {
		case 11:
		case 13:
		case 15:
			this->playerMember->startPosMaybe.x = player->respawnPosition.x;
			this->playerMember->startPosMaybe.y = player->respawnPosition.y;
			this->playerMember->startPosMaybe.z = player->respawnPosition.z;
			this->playerMember->startAngleX = player->respawnAngles[0];
			this->playerMember->startAngleMaybe = player->respawnAngles[1];
			this->playerMember->startAngleZ = player->respawnAngles[2];
			break;
		default:
			this->playerMember->startPosMaybe.x = player->position.x;
			this->playerMember->startPosMaybe.y = player->position.y;
			this->playerMember->startPosMaybe.z = player->position.z;
			this->playerMember->startAngleX = player->angleX;
			this->playerMember->startAngleMaybe = player->angleY;
			this->playerMember->startAngleZ = player->angleZ;
			break;
		}
		this->playerMember->movementState = 0;
		this->playerMember->inputRecord = NULL;
		this->playerMember->path = NULL;
	}
	this->inputSkipped_MAYBE = FALSE;
	this->lastInput = input;
}

// Address: 0x000A6190
// Status: matching
void CPlayerInput::ResetState() {
	this->state = 0;
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player != NULL) {
		player->NextState(0);
	}
}

// Address: 0x000A61C0
// Status: matching
// Starts the state of the member: a replay (1) or a recording (2) at the
// member's records, or the member's route (4).
void CPlayerInput::StartMemberState(SomePerPlayerObjMember * member) {
	switch (this->state) {
	case 1:
		this->record = (InputRecord *)member->inputRecord;
		break;
	case 2:
		this->playerMember->recordOffset = 0;
		this->record = (InputRecord *)member->inputRecord;
		break;
	case 14:   // port: a race session's racer with a route (a test: JSRF_TEST_AI, above)
		if (member->path != NULL) {
			this->route = (Route *)member->path;
		}
		break;
	case 4:
		this->route = (Route *)member->path;
		if (this->sectionRegion != NULL) {
			g_routeSectionManager.RemoveRegion(this->sectionRegion);
			this->sectionRegion = NULL;
		}
		if (this->route->sections != 0) {
			this->sectionRegion = g_routeSectionManager.AddSectionRegion((SectionSource *)this->route->sections, this->route->sectionCount, this->controllerIndex, this->team);
		}
		break;
	}
	memset(&this->lastInput, 0, sizeof(this->lastInput));
	this->atRecordStart = TRUE;
	this->nodeFlags = 0;
}

// Address: 0x000A6270
// Status: matching
// Sets the state and turns the player towards the point (in the player's
// tilted frame).
void CPlayerInput::TurnTowards(D3DVECTOR * point, int state, int animation) {
	this->state = state;
	this->dialogueAnimation = animation;
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player != NULL) {
		D3DVECTOR local;
		D3DVECTOR d;
		vDiff(&d, point, &player->position);
		PushIdentityMatrix();
		RotateX(player->angleX);
		RotateZ(player->angleZ);
		TransposeMatrix();
		TransformNormal(&local.x, &d.x);
		PopMatrix();
		player->otherAngle = ATan(local.x, local.z);
		player->someAngleYZ = player->angleX;
		player->someAngleXY = player->angleZ;
		player->speedForwards = 0.0f;
		player->someSpeed = 0.0f;
	}
}

// Address: 0x000A6340
// Status: matching
void CPlayerInput::setTwoFields(int State, int animation) {
	this->state = State;
	this->dialogueAnimation = animation;
}

// Address: 0x000A6360
// Status: matching
void CPlayerInput::setAutoskate(D3DVECTOR * target) {
	this->state = 3;
	this->autoskateTarget = *target;
}

// Address: 0x000A6390
// Status: matching
void CPlayerInput::setWillPlayVictoryDance(BOOL bVal) {
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player != NULL) {
		player->willPlayVictoryDance = bVal;
	}
}

// Address: 0x000A63C0
// Status: matching
void CPlayerInput::setSomethingTo1() {
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player != NULL) {
		player->introRequested_MAYBE = 1;
	}
}

// Address: 0x000A63F0
// Status: matching
void CPlayerInput::setSomeFieldToOne() {
	this->inputSkipped_MAYBE = TRUE;
}

// Address: 0x000A6400
// Status: matching
// Condition of a route entry: always (0), FlagsTaken equal to the value
// (1), g_CarriedBall.IsCarriedByTeam of the team (2), or a player of another
// team (3).
BOOL CPlayerInput::IsConditionMet(PathGraph * condition) {
	switch (condition->condition) {
	case 0:
		return TRUE;
	case 1:
		if (FlagsTaken() == condition->conditionValue) {
			return TRUE;
		}
		break;
	case 2:
		if (g_CarriedBall.IsCarriedByTeam(this->team)) {
			return TRUE;
		}
		break;
	case 3: {
		int player;
		int team;
		if (g_CarriedBall.GetCarrier(&player, &team) && team != this->team) {
			return TRUE;
		}
		break;
	}
	}
	return FALSE;
}

// Address: 0x000A6490
// Status: matching
// Whether the player is in a node of the current path.
BOOL CPlayerInput::IsOnPath(PathGraph * graph) {
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player != NULL) {
		for (UINT i = 0; i < this->pathNodeCount; i++) {
			PathNode * node = &graph->nodes[this->pathNodes[i]];
			if (someVecsDirectionCheck(&player->position, (D3DVECTOR *)node)) {
				return TRUE;
			}
		}
	}
	return FALSE;
}

 // nodes visited by the search

// Address: 0x000A6510
// Status: matching
// Depth-first search through the graph from the node towards the node that
// contains from; path holds the nodes so far (depth of them), length their
// length. A shorter path than bestPathLength replaces the current one. Each node
// caches its remaining length in remainingLengths (negative: not
// searched, 0: no way). *best receives the shortest remaining length.
// Each recursive call takes a child pointer local (it puts the node in ecx,
// so the two calls of the cached branch stay two blocks that share the push
// of the node and the call, as in the original); the store of pathFirstNode comes
// first so path[0] is read before the stores.
// One `return found` at the end (VC7 duplicates the tail into two exits): with
// a second one inside `if (found)` found has one reference more than shortest
// and takes the lower stack slot (slot order: size, then reference count, then
// last reference; docs/compiler.md). found is initialized first.
BOOL CPlayerInput::SearchGraph(PathGraph * graph, PathNode * node, D3DVECTOR * from, UINT * path, UINT depth, float length, D3DVECTOR * to, float * best, int graphIndex) {
	BOOL found = FALSE;
	float shortest = 0.0f;
	g_searchNodeCount++;
	if (depth < 0x200) {
		if (someVecsDirectionCheck(from, (D3DVECTOR *)node)) {
			float dist = vDist(from, to);
			*best = dist;
			dist += length;
			if (dist < this->bestPathLength) {
				for (UINT i = 0; i < depth; i++) {
					this->pathNodes[i] = path[i];
				}
				this->pathFirstNode = path[0];
				this->bestPathLength = dist;
				this->pathNodeCount = depth;
				this->pathGraph = graphIndex;
				return TRUE;
			}
			return FALSE;
		}
		for (UINT j = 0; j < node->neighbourCount; j++) {
			UINT k;
			for (k = 0; k < depth; k++) {
				if (path[k] == node->neighbours[j]) {
					break;
				}
			}
			if (k < depth) {
				continue;
			}
			path[depth] = node->neighbours[j];
			if (this->remainingLengths[path[depth]] != 0.0f) {
				float next = vDist(&graph->nodes[path[depth]].position, to) + length;
				if (this->remainingLengths[path[depth]] < 0.0f) {
					float rest;
					PathNode * child = &graph->nodes[path[depth]];
					if (this->SearchGraph(graph, child, from, path, depth + 1, next, &child->position, &rest, graphIndex)) {
						found = TRUE;
						if (rest == 0.0f) {
							this->remainingLengths[path[depth]] = 0.0f;
						} else {
							this->remainingLengths[path[depth]] = rest;
							if (shortest == 0.0f) {
								shortest = rest;
							} else if (shortest > rest) {
								shortest = rest;
							}
						}
					} else {
						this->remainingLengths[path[depth]] = 0.0f;
					}
				} else {
					float total = next + this->remainingLengths[path[depth]];
					if (total < this->bestPathLength) {
						float rest;
						shortest = this->remainingLengths[path[depth]];
						if (this->pathGraph == graphIndex) {
							UINT n = path[depth];
							for (k = 0; k < this->pathNodeCount; k++) {
								if (this->pathNodes[k] == n) {
									break;
								}
							}
							if (k < this->pathNodeCount) {
								for (UINT m = k; m < this->pathNodeCount; m++) {
									path[depth + m - k] = this->pathNodes[m];
								}
								this->pathNodeCount += depth - k;
								for (UINT m2 = 0; m2 < this->pathNodeCount; m2++) {
									this->pathNodes[m2] = path[m2];
								}
								this->pathFirstNode = path[0];
								this->bestPathLength = total;
								found = TRUE;
								continue;
							}
							PathNode * child = &graph->nodes[n];
							if (this->SearchGraph(graph, child, from, path, depth + 1, next, &child->position, &rest, graphIndex)) {
								found = TRUE;
							}
						} else {
							PathNode * child = &graph->nodes[path[depth]];
							if (this->SearchGraph(graph, child, from, path, depth + 1, next, &child->position, &rest, graphIndex)) {
								found = TRUE;
							}
						}
					}
				}
			}
		}
	}
	if (found) {
		*best = shortest;
	} else {
		*best = 0.0f;
	}
	return found;
}

// Address: 0x000A68D0
// Status: matching
// Whether the player is in a goal node (kind 0 or 1) of the graph.
BOOL CPlayerInput::IsInGoalNode(PathGraph * graph) {
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);
	if (player != NULL) {
		for (UINT i = 0; i < graph->nodeCount; i++) {
			if (graph->nodes[i].kind <= 1 && someVecsDirectionCheck(&player->position, (D3DVECTOR *)&graph->nodes[i])) {
				return TRUE;
			}
		}
	}
	return FALSE;
}

// Address: 0x000A6950
// Status: matching
// Inline: also expanded in FindPath and FillComputerInput.
inline BOOL CPlayerInput::IsSectionBlocked(int * sectionIndices, int sectionCount) {
	if (this->sectionRegion != NULL) {
		return !g_routeSectionManager.IsSectionPassable(this->sectionRegion, sectionIndices, sectionCount);
	}
	return TRUE;
}

// Address: 0x000A6AF0
// Status: matching
// CPlayerInput::`scalar deleting destructor', generated with the vtable.

extern D3DVECTOR g_chaseEyeOffset;

extern UINT g_chaseFov;

extern D3DVECTOR g_wallEyeOffset;

extern D3DVECTOR g_verticalGrindEyeOffset;

extern D3DVECTOR g_verticalGrindTargetOffset;

extern UINT g_cameraFov;

extern UINT g_spareFov_MAYBE;

extern D3DVECTOR g_playerTargetOffset;

extern BoostQuadVertex g_boostQuadVertices[4];

extern ScreenQuadVertex g_boostBlendVertices[4];

extern WORD g_boostQuadIndices[6];

extern float g_boostBumpMatrix[4];

extern D3DVECTOR g_lockOnOffsets[2];

extern D3DVECTOR g_graffitiOffsets[2];

extern D3DVECTOR g_halfpipeAirEyeOffset;

extern D3DVECTOR g_halfpipeAirTargetOffset;

extern D3DVECTOR g_handplantEyeOffset;

extern D3DVECTOR g_handplantTargetOffset;

extern PlayerCameraModeFunc g_modeEnterFunctions[15];

extern PlayerCameraModeFunc g_modeExec0Functions[15];

extern PlayerCameraModeFunc cameraModeFunctions[15];

extern D3DRECT g_viewportsByPlayerCount[5][4];

extern ScreenQuadVertex g_fadeOverlayVertices[3];

extern UINT someControllerMapping[8];
// Address: 0x00215770
UINT someControllerMapping[8] = { 0, 1, 2, 3, 4, 0, 0, 0 };


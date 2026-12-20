/* JSRF Decompilation: JSRF/Menu/PauseMapItems.cpp
CPauseMap, 0x001145F0-0x00114A80.
*/

#include "PauseMap.hpp"
#include "../Input/PadHost.hpp"

// Address: 0x001145F0
// Status: matching
// Deletes the map when the 0x1167 object is gone; pulses the fade between 0 and 1.5; while the
// 0x1167 object is in state 3 the right stick tilts the map (x clamps, y wraps); steps the path.
void CPauseMap::Exec0CoveredPause() {
	CPauseScreen * owner = (CPauseScreen *)g_lpActMan->GetAction(eACTID_UNKNOWN_0x1167);
	if (owner == NULL) {
		if (this != NULL) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
		return;
	}
	this->fade = this->fadeStep * (1.0f / 30.0f) + this->fade;
	if (this->fadeStep > 0.0f) {
		if (this->fade >= 1.5f) {
			this->fade = 1.5f;
			this->fadeStep = -1.0f;
		}
	} else if (this->fade <= 0.0f) {
		this->fade = 0.0f;
		this->fadeStep = 1.0f;
	}
	if (owner->state == 3) {
		float y = g_activeControllerInput_MAYBE.rStickY1;
		if (FAbs(y) >= 0.5f) {
			this->tiltX += y * 0.01f;
			if (this->tiltX > 1.0f) {
				this->tiltX = 1.0f;
			}
			if (this->tiltX < -1.0f) {
				this->tiltX = -1.0f;
			}
		}
		float x = g_activeControllerInput_MAYBE.rStickX2;
		if (FAbs(x) >= 0.5f) {
			this->tiltY += x * 0.01f;
			if (this->tiltY > 1.0f) {
				this->tiltY = -1.0f;
			}
			if (this->tiltY < -1.0f) {
				this->tiltY = 1.0f;
			}
		}
	}
	this->StepPath();
}

static inline MapObject & MapItem(PauseOptions * settings, UINT i) {
	MapObject * items = settings->mapObjects;
	return items[i];
}

// Address: 0x00114790
// Status: matching
// Quality: stand-in (every pin is read through a helper that copies the table pointer, for the operand order)
// Draws the pins of the mission at their places: the flat ones (kinds 1, 2) and the standing
// ones (0xC-0x22) are projected to the screen and drawn in front of the map, a line (kind 3)
// is drawn from this point to the next one if that is a line too (then both are used).
// Every pin field is read through MapItem: settings->mapObjects[i] written directly gives
// [items + offset] addresses, the copy of items in the helper's local gives the original's
// [offset + items] (VC7 strength-reduces i * 0x14 into its own byte offset).
void CPauseMap::DrawMapItems() {
	float zero[3] = { 0.0f, 0.0f, 0.0f };
	float position[3];
	CPauseScreen * owner = (CPauseScreen *)g_lpActMan->GetAction(eACTID_UNKNOWN_0x1167);
	PauseOptions * settings;
	if (owner != NULL && (settings = owner->pauseOptions) != NULL) {
		D3DVECTOR projected;
		float screen[2];
		for (UINT i = 0; i < settings->mapObjectCnt; i++) {
			PushMatrix();
			position[0] = MapItem(settings, i).position.x * 0.01f;
			position[1] = MapItem(settings, i).position.y * 0.01f;
			position[2] = MapItem(settings, i).position.z * 0.01f;
			SetTranslateTransformedCoord(position);
			switch (MapItem(settings, i).type) {
			case 0xC: case 0xD: case 0xE: case 0xF: case 0x10: case 0x11: case 0x12: case 0x13:
			case 0x14: case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1A: case 0x1B:
			case 0x1C: case 0x1D: case 0x1E: case 0x1F: case 0x20: case 0x21: case 0x22:
				TransformVertex(&projected.x, zero);
				g_pMGameGLInterface->projectHomogeneous(screen, &projected);
				PushIdentityMatrix();
				SetTranslateTransformedCoord(&this->offset.x);
				TranslateX(screen[0] * 0.1f);
				TranslateY(screen[1] * -0.1f);
				TranslateZ(1.0f);
				g_pMGameGLInterface->SetDepthBias(-25.0f);
				Scale(1.4f, 1.4f, 0.0f);
				if (this->sprites[MapItem(settings, i).type] != NULL) {
					this->sprites[MapItem(settings, i).type]->Draw(NULL, 0.0f);
				}
				g_pMGameGLInterface->SetDepthBias(0.0f);
				PopMatrix();
				break;
			case 1: case 2:
				TransformVertex(&projected.x, zero);
				g_pMGameGLInterface->projectHomogeneous(screen, &projected);
				PushIdentityMatrix();
				SetTranslateTransformedCoord(&this->offset.x);
				TranslateX(screen[0] * 0.1f);
				TranslateY(screen[1] * -0.1f);
				g_pMGameGLInterface->SetDepthBias(-25.0f);
				if (this->sprites[MapItem(settings, i).type] != NULL) {
					this->sprites[MapItem(settings, i).type]->Draw(NULL, 0.0f);
				}
				g_pMGameGLInterface->SetDepthBias(0.0f);
				PopMatrix();
				break;
			case 3: {
				g_pMGameGLInterface->SetDepthBias(0.0f);
				MapObject * item = &MapItem(settings, i);
				if (item[1].type == 3) {
					int angle = this->HeadingBetween(&item->position.x, &item[1].position.x);
					if (this->sprites[MapItem(settings, i).type] != NULL) {
						PushMatrix();
						RotateY(angle);
						this->sprites[MapItem(settings, i).type]->Draw(NULL, 0.0f);
						PopMatrix();
					}
					i++;
				} else if (this->sprites[MapItem(settings, i).type] != NULL) {
					PushMatrix();
					this->sprites[MapItem(settings, i).type]->Draw(NULL, 0.0f);
					PopMatrix();
				}
				break;
			}
			}
			PopMatrix();
		}
	}
}

// Address: 0x00114A80
// Status: matching
// Draws the children, then (phases 0, 8 and 0x13) the map: the camera of the stage with the
// tilt of the stick, the map file, the markers (tags, talk characters, souls, path, ball, target),
// the pins of the mission, the other players and then the first player, who is drawn turned.
// Phase 7 sets the draw order key. The original rounds the fade to 0..255 and drops the result.
BOOL PauseSettingsOpen();   // port: Menu/PauseSettings.cpp
BOOL NetGhostWhere(int index, D3DVECTOR * at);   // port: Player/NetGhost.cpp
void NetGhostMapName(int index);

void CPauseMap::DrawListCoveredPause(unsigned phase) {
	if (PauseSettingsOpen()) return;   // port: the settings take the screen
	float zero[3] = { 0.0f, 0.0f, 0.0f };
	float position[3];
	float fade = this->fade;
	if (fade > 1.0f) {
		fade = 1.0f;
	}
	rint(fade * 255.0f);
	D3DRECT viewport = { 0, 0, 640, 480 };
	g_pMGameGLInterface->SetDepthBias(0.0f);
	g_pMGameGLInterface->setViewport(&viewport);
	g_pMGameGLInterface->SetProjection(0x3555, 1.0f, 4000.0f);
	g_lpActMan->DrawChildren();
	CPauseScreen * owner = (CPauseScreen *)g_lpActMan->GetAction(eACTID_UNKNOWN_0x1167);
	if (owner == NULL) {
		return;
	}
	switch (phase) {
	case 0:
	case 8:
	case 0x13: {
		PushIdentityMatrix();
		LookAt(&this->target.x, zero, 0);
		SetTranslateTransformedCoord(&this->position.x);
		RotateCoord(this->angles, 0);
		if (StageIndex(owner->stageId) != 2 && StageIndex(owner->stageId) != 7) {
			float tiltX = this->tiltX * 90.0f;
			RotateX((int)(tiltX * (65536.0f / 360.0f)));
			float tiltY = this->tiltY * 360.0f;
			RotateY((int)(tiltY * (65536.0f / 360.0f)));
		}
		PushMatrix();
		if (this->map != NULL) {
			SetTranslateTransformedCoord(this->map->meshes[1].nodeMatrix.m);
		}
		LightSettings light = *g_lightStack.ptrIntoArray1;
		light.lightDirection1.x = 0.0f;
		light.lightDirection1.y = 0.0f;
		light.lightDirection1.z = 1.0f;
		light.fogEnable = FALSE;
		light.lightColour = 0xFFFFFF;
		light.ambient = 0;
		g_lightStack.PushPart();
		g_lightStack.SetPart(&light);
		g_lightStack.ApplyPartLights(FALSE);
		this->DrawMapItems();
		this->DrawTagMarkers();
		this->DrawTalkMarkers();
		this->DrawSoulMarkers();
		this->DrawPath();
		this->DrawBallMarker();
		this->DrawTargetMarker();
		for (int i = 0; i < owner->mapObjectCnt; i++) {
			PushMatrix();
			position[0] = owner->mapObjects[i].position.x * 0.01f;
			position[1] = owner->mapObjects[i].position.y * 0.01f;
			position[2] = owner->mapObjects[i].position.z * 0.01f;
			SetTranslateTransformedCoord(position);
			Scale(this->scale, this->scale, this->scale);
			switch (owner->mapObjects[i].type) {
			case 1: case 4: case 5: case 7: case 10: case 11: case 12: case 13: case 14:
			case 18: case 19: case 20: case 21: case 22:
				if (this->sprites[10] != NULL) this->sprites[10]->Draw(NULL, 0.0f);
				break;
			default:
				if (this->sprites[11] != NULL) this->sprites[11]->Draw(NULL, 0.0f);
				break;
			}
			PopMatrix();
		}
		for (int i = 0; i < owner->playerCount; i++) {
			if (owner->players[i].charId != (int)g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1)) {
				PushMatrix();
					position[0] = owner->players[i].position.x * 0.01f;
				position[1] = owner->players[i].position.y * 0.01f;
				position[2] = owner->players[i].position.z * 0.01f;
				SetTranslateTransformedCoord(position);
				Scale(this->scale, this->scale, this->scale);
				if (this->sprites[7] != NULL) this->sprites[7]->Draw(NULL, 0.0f);
				if (owner->pauseOptions->showPauseIntro == 7 && g_CarriedBall.IsCarriedBy(owner->players[i].charId) && this->sprites[6] != NULL) {
					this->sprites[6]->Draw(NULL, 0.0f);
				}
				PopMatrix();
			}
		}
		// port: the other players of the online world who are in this stage, where they are now, as the versus
		// game's other players are shown
		for (int i = 0; i < 28; i++) {
			D3DVECTOR at;
			if (!NetGhostWhere(i, &at)) continue;
			PushMatrix();
			position[0] = at.x * 0.01f;
			position[1] = at.y * 0.01f;
			position[2] = at.z * 0.01f;
			SetTranslateTransformedCoord(position);
			NetGhostMapName(i);   // their name over it
			Scale(this->scale, this->scale, this->scale);
			if (this->sprites[7] != NULL) this->sprites[7]->Draw(NULL, 0.0f);
			PopMatrix();
		}
		for (int i = 0; i < owner->playerCount; i++) {
			if (owner->players[i].charId == (int)g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1)) {
				PushMatrix();
					position[0] = owner->players[i].position.x * 0.01f;
				position[1] = owner->players[i].position.y * 0.01f;
				position[2] = owner->players[i].position.z * 0.01f;
				SetTranslateTransformedCoord(position);
				RotateY(owner->players[i].angle + 0x8000);
				Scale(this->scale, this->scale, this->scale);
				if (this->sprites[9] != NULL) this->sprites[9]->Draw(NULL, 0.0f);
				if (owner->pauseOptions->showPauseIntro == 7 && g_CarriedBall.IsCarriedBy(owner->players[i].charId) && this->sprites[6] != NULL) {
					this->sprites[6]->Draw(NULL, 0.0f);
				}
				PopMatrix();
			}
		}
		PopMatrix();
		g_pMGameGLInterface->SetDepthBias(0.0f);
		if (this->map != NULL) this->map->Draw(NULL, 0.0f);
		g_lightStack.PopPart();
		PopMatrix();
		g_pMGameGLInterface->SetDepthBias(0.0f);
		break;
	}
	case 7:
		this->m_fZ = 5.0f;
		break;
	}
}

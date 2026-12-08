/* Port: the play demo files and the per-player record (WideDemo.hpp). */
#include <string.h>
#include "WideDemo.hpp"
#include "WideFiles.hpp"
#include "FileTypeReaders.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Mission/CMission.hpp"

void WidePlayerRecord(SomePerPlayerObjMember * out, const PlayerRecordDisc * disc, DWORD * stream) {
	out->state = disc->state;
	out->startFlags_MAYBE = disc->startFlags;
	out->startSpeed = disc->startSpeed;
	out->startPosMaybe.x = disc->startPos[0];
	out->startPosMaybe.y = disc->startPos[1];
	out->startPosMaybe.z = disc->startPos[2];
	out->startAngleX = disc->startAngleX;
	out->startAngleMaybe = disc->startAngleMaybe;
	out->startAngleZ = disc->startAngleZ;
	out->movementState = disc->movementState;
	out->recordOffset = disc->recordOffset;
	out->inputRecord = stream;
	out->path = NULL;
}

void WidePlayerRecordDisc(PlayerRecordDisc * out, const SomePerPlayerObjMember * record) {
	out->state = record->state;
	out->startFlags = record->startFlags_MAYBE;
	out->startSpeed = record->startSpeed;
	out->startPos[0] = record->startPosMaybe.x;
	out->startPos[1] = record->startPosMaybe.y;
	out->startPos[2] = record->startPosMaybe.z;
	out->startAngleX = record->startAngleX;
	out->startAngleMaybe = record->startAngleMaybe;
	out->startAngleZ = record->startAngleZ;
	out->movementState = record->movementState;
	out->recordOffset = record->recordOffset;
	out->inputRecord = sizeof(PlayerRecordDisc);
	out->path = 0;
}

DWORD * PlayerRecordStream(SomePerPlayerObjMember * record) {
	return (DWORD *)((BYTE *)record + sizeof(SomePerPlayerObjMember));
}

DemoEntry * WideLoadDemo(const DemoFileDisc * file) {
	const BYTE * base = (const BYTE *)file;
	UINT count = file->count;
	// the entries, the player records and the camera entries, one block
	UINT players = 0, cameras = 0;
	const DemoEntryDisc * in = file->entries;
	for (UINT i = 0; i < count; i++) {
		for (UINT k = 0; k < 4; k++) {
			if (in[i].players[k] != 0) players++;
		}
		if (in[i].cameras != 0) cameras += in[i].cameraCount;
	}
	size_t bytes = (size_t)count * sizeof(DemoEntry) + (size_t)players * sizeof(SomePerPlayerObjMember) + (size_t)cameras * sizeof(DemoCamEntry);
	BYTE * block = (BYTE *)operator new(bytes ? bytes : 1);
	if (block == NULL) {
		return NULL;
	}
	DemoEntry * entries = (DemoEntry *)block;
	SomePerPlayerObjMember * record = (SomePerPlayerObjMember *)(entries + count);
	DemoCamEntry * camera = (DemoCamEntry *)(record + players);
	for (UINT i = 0; i < count; i++) {
		DemoEntry * out = &entries[i];
		out->frames = in[i].frames;
		for (UINT k = 0; k < 4; k++) {
			if (in[i].players[k] != 0) {
				const PlayerRecordDisc * disc = (const PlayerRecordDisc *)(base + in[i].players[k]);
				WidePlayerRecord(record, disc, (DWORD *)((const BYTE *)disc + sizeof(PlayerRecordDisc)));
				out->players[k] = record++;
			} else {
				out->players[k] = NULL;
			}
		}
		out->cameraCount = in[i].cameraCount;
		if (in[i].cameras != 0) {
			out->cameras = camera;
			const DemoCamDisc * disc = (const DemoCamDisc *)(base + in[i].cameras);
			for (UINT t = 0; t < in[i].cameraCount; t++, camera++) {
				camera->frames = disc[t].frames;
				camera->flags = disc[t].flags;
				camera->mode = disc[t].mode;
				camera->keys = disc[t].keys != 0 ? WideLoadCamera((const CameraDisc *)(base + disc[t].keys)) : NULL;
				camera->eye.x = disc[t].eye[0];
				camera->eye.y = disc[t].eye[1];
				camera->eye.z = disc[t].eye[2];
				camera->target.x = disc[t].target[0];
				camera->target.y = disc[t].target[1];
				camera->target.z = disc[t].target[2];
				camera->projection_MAYBE = disc[t].projection;
				camera->angle_MAYBE = disc[t].angle;
			}
		} else {
			out->cameras = NULL;
		}
	}
	WideOwn(file, block);
	return entries;
}

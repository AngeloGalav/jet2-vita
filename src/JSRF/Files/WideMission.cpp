/* Port: the loader of the mission file (WideMission.hpp). */
#include <string.h>
#include "WideMission.hpp"
#include "WideFiles.hpp"
#include "WideDemo.hpp"   // PlayerRecordDisc
#include "../Mission/CMission.hpp"
#include "../Mission/MissionObjectManager.hpp"
#include "../Mission/RacePathManager.hpp"
#include "../Stage/CSysTagManager.hpp"
#include "../Stage/CSysChallengeRegionManager.hpp"
#include "../Stage/CSysDeathWarpManager.hpp"
#include "../Stage/CSysRouteSectionManager.hpp"
#include "../Stage/GraphSearch.hpp"
#include "../Actor/CStopWalker_MAYBE.hpp"
#include "../Actor/CPathThrower_MAYBE.hpp"
#include "../Effect/CEffectList.hpp"
#include "../Effect/CScatterEffect_MAYBE.hpp"
#include "../Event/PlayerCameraModes.hpp"

// What the structures hold at the offsets the file's records have them at (the builder copies by member name; the layout
// of the file's record is the Disc structure's)
static_assert(sizeof(RoutePoint) >= 0x18 && offsetof(RoutePoint, length) == 0x0C && offsetof(RoutePoint, frames) == 0x10, "RoutePoint");
static_assert(sizeof(TalkCharacter) >= 0x170 && offsetof(TalkCharacter, entries) <= 0x168 + 4, "TalkCharacter");
static_assert(sizeof(TagVolume) == 0x90, "TagVolume");
static_assert(sizeof(D3DVECTOR) == 12 && sizeof(PlayerAngles) == 12 && sizeof(Angles) == 12, "vectors");

// ---- the arena ----------------------------------------------------------------------------------------------------

// Everything one load builds is zeroed memory taken from chunks of the game's operator new; each chunk is recorded with
// WideOwn for the file's block, and goes when the block does.
struct MissionArena {
	const BYTE * block;
	BYTE *       cur;
	BYTE *       end;
};

static void * Take(MissionArena & a, size_t bytes) {
	bytes = (bytes + 15) & ~(size_t)15;
	if (a.cur == NULL || (size_t)(a.end - a.cur) < bytes) {
		size_t size = bytes > 0x10000 ? bytes : 0x10000;
		BYTE * chunk = (BYTE *)operator new(size);
		memset(chunk, 0, size);
		WideOwn(a.block, chunk);
		a.cur = chunk;
		a.end = chunk + size;
	}
	void * p = a.cur;
	a.cur += bytes;
	return p;
}

template <class T> static T * TakeArray(MissionArena & a, UINT count) {
	return (T *)Take(a, (size_t)(count ? count : 1) * sizeof(T));
}

// ---- the pointers the old loader made ------------------------------------------------------------------------------

// RebasePtr: the offset becomes an address in the file even when it is 0
static inline void * At(const BYTE * base, UINT off) {
	return (void *)(base + off);
}
// RebaseIfSet: an offset of 0 stays 0
static inline void * IfSet(const BYTE * base, UINT off) {
	return off > 0 ? (void *)(base + off) : NULL;
}

static inline D3DVECTOR Vec(const float * v) {
	D3DVECTOR r;
	r.x = v[0];
	r.y = v[1];
	r.z = v[2];
	return r;
}

// A header: the offset is set (below) by the caller, the count is the file's
static inline void Header(OffCnt & out, const MissionListDisc & d, void * items) {
	out.offset.p = items;
	out.count = d.count;
}

// The commands and exits: the opcodes 0xBE-0xC0, 0xE8-0xEA and 0xEF take offsets of strings as their first seven
// arguments, 0 stays 0; every other argument (and every argument of any other opcode) is the word of the file
static bool OpcodeHasStrings(int opcode) {
	switch (opcode) {
	case 0xBE: case 0xBF: case 0xC0:
	case 0xE8: case 0xE9: case 0xEA:
	case 0xEF:
		return true;
	}
	return false;
}

// The strings are the text in each language, Japanese first: the game's five, then Italian, which a European disc's
// missions have, then one that no disc uses. Italian is played as the game's fifth language (host/window.cpp
// HostLanguage), so its text is given where the game reads Spanish's.
extern "C" int HostLanguageChosen(void);   // host/window.cpp
static void BuildArgs(CmdArg * out, int opcode, const UINT * args, const BYTE * base) {
	bool strings = OpcodeHasStrings(opcode);
	for (int j = 0; j < 16; j++) {
		if (strings && j < 7) {
			out[j].s = (char *)IfSet(base, args[j]);
		} else {
			out[j].i = (int)args[j];
		}
	}
	if (strings && HostLanguageChosen() == 5) {
		out[4].s = out[5].s;
	}
}

// ---- the lists --------------------------------------------------------------------------------------------------

// A list of lists whose items are plain: the item offsets are the old loader's RebaseIfSet (always: when always is
// true RebasePtr, the offset 0 giving the start of the file)
static OffCnt * BuildLists(MissionArena & a, const BYTE * base, const MissionListDisc & list, bool always) {
	OffCnt * out = TakeArray<OffCnt>(a, list.count);
	const ListDisc * d = (const ListDisc *)(base + list.offset);
	for (UINT i = 0; i < list.count; i++) {
		out[i].offset.p = always ? At(base, d[i].items) : IfSet(base, d[i].items);
		out[i].count = d[i].count;
	}
	return out;
}

static void BuildCmds(MissionArena & a, const BYTE * base, OffCnt & out, const MissionListDisc & list) {
	out.count = list.count;
	if (list.offset == 0) {
		out.offset.p = NULL;
		return;
	}
	Cmd * cmds = TakeArray<Cmd>(a, list.count);
	const CmdDisc * d = (const CmdDisc *)(base + list.offset);
	for (UINT i = 0; i < list.count; i++) {
		cmds[i].header.conditions.offset.p = IfSet(base, d[i].conditions.offset);
		cmds[i].header.conditions.count = d[i].conditions.count;
		cmds[i].header.writes.offset.p = IfSet(base, d[i].writes.offset);
		cmds[i].header.writes.count = d[i].writes.count;
		cmds[i].header.opcode = d[i].opcode;
		BuildArgs(cmds[i].args, d[i].opcode, d[i].args, base);
	}
	out.offset.p = cmds;
}

// A path segment (a PathGraph): the offsets are cleared when the count is zero
static void BuildPathGraph(MissionArena & a, const BYTE * base, PathGraph * out, const PathGraphDisc * d) {
	out->condition = d->condition;
	out->conditionValue = d->conditionValue;
	memset(out->pad_0x08, 0, sizeof(out->pad_0x08));
	memcpy(out->pad_0x08, d->pad_0x08, sizeof(out->pad_0x08));
	out->nodes = NULL;
	out->nodeCount = d->nodes.count;
	out->sectionIndices = NULL;
	out->sectionCount = (int)d->sections.count;
	if (d->nodes.count > 0) {
		PathNode * nodes = TakeArray<PathNode>(a, d->nodes.count);
		const PathNodeDisc * n = (const PathNodeDisc *)(base + d->nodes.offset);
		for (UINT k = 0; k < d->nodes.count; k++) {
			memcpy(nodes[k].pad_0x00, n[k].volume, sizeof(nodes[k].pad_0x00));
			nodes[k].position = Vec(n[k].position);
			nodes[k].kind = n[k].kind;
			memcpy(nodes[k].pad_0xA0, n[k].pad_0xA0, sizeof(nodes[k].pad_0xA0));
			nodes[k].stickMagnitude = n[k].stickMagnitude;
			nodes[k].flags = n[k].flags;
			nodes[k].sectionIndices = n[k].sectionIndices.count > 0 ? (int *)At(base, n[k].sectionIndices.offset) : NULL;
			nodes[k].sectionCount = (int)n[k].sectionIndices.count;
			nodes[k].neighbours = n[k].neighbours.count > 0 ? (UINT *)At(base, n[k].neighbours.offset) : NULL;
			nodes[k].neighbourCount = n[k].neighbours.count;
			memcpy(nodes[k].pad_0xC4, n[k].pad_0xC4, sizeof(nodes[k].pad_0xC4));
		}
		out->nodes = nodes;
	}
	if (d->sections.count > 0) {
		out->sectionIndices = (int *)At(base, d->sections.offset);
	}
}

static_assert(sizeof(((PathNode *)0)->pad_0x00) == 0x90 && sizeof(((PathNode *)0)->pad_0xA0) == 0x0C && sizeof(((PathNode *)0)->pad_0xC4) == 0x0C, "PathNode pads");
static_assert(sizeof(((PathGraph *)0)->pad_0x08) == 8, "PathGraph pad");

// ---- the whole file --------------------------------------------------------------------------------------------

MissionBin * WideLoadMission(void * block) {
	const BYTE * base = (const BYTE *)block;
	if (base == NULL) {
		return NULL;
	}
	const MissionBinDisc * d = (const MissionBinDisc *)base;
	MissionArena arena = { base, NULL, NULL };
	MissionArena & a = arena;
	MissionBin * out = (MissionBin *)Take(a, sizeof(MissionBin));

	out->stageId = d->stageId;
	for (int i = 0; i < 5; i++) out->missionFlags[i] = d->missionFlags[i];
	out->global19FValue_MAYBE = d->global19FValue;
	out->multipleControllers = d->multipleControllers;
	out->professorKMode = d->professorKMode;
	memcpy(out->pad_0x24, d->pad_0x24, sizeof(out->pad_0x24));
	memcpy(out->pad_0x124, d->pad_0x124, sizeof(out->pad_0x124));
	memcpy(out->playerItemWeights, d->playerItemWeights, sizeof(out->playerItemWeights));
	out->totalTags = d->totalTags;

	// resources: the conditions and the flags to write
	{
		void * items = NULL;
		if (d->resources.offset > 0) {
			Resource * res = TakeArray<Resource>(a, d->resources.count);
			const ResourceDisc * r = (const ResourceDisc *)(base + d->resources.offset);
			for (UINT i = 0; i < d->resources.count; i++) {
				res[i].resType = (eRESTYPE)r[i].resType;
				res[i].dwResId = r[i].resId;
				res[i].conditions.offset.p = IfSet(base, r[i].conditions.offset);
				res[i].conditions.count = r[i].conditions.count;
				res[i].writes.offset.p = IfSet(base, r[i].writes.offset);
				res[i].writes.count = r[i].writes.count;
				res[i].unknown[0] = r[i].unknown[0];
				res[i].unknown[1] = r[i].unknown[1];
			}
			items = res;
		}
		Header(out->resources, d->resources, items);
	}
	Header(out->coordinates, d->coordinates, IfSet(base, d->coordinates.offset));

	// the tags: a list of entries; an entry of kind 0 has a record with four offsets (from the start of the file)
	{
		void * items = NULL;
		if (d->tagLists.offset > 0) {
			BinTagList * lists = TakeArray<BinTagList>(a, d->tagLists.count);
			const ListDisc * l = (const ListDisc *)(base + d->tagLists.offset);
			for (UINT i = 0; i < d->tagLists.count; i++) {
				lists[i].entries = NULL;
				lists[i].count = l[i].count;
				if (l[i].items > 0) {
					BinTagEntry * entries = TakeArray<BinTagEntry>(a, l[i].count);
					const TagEntryDisc * e = (const TagEntryDisc *)(base + l[i].items);
					for (UINT j = 0; j < l[i].count; j++) {
						entries[j].kind = e[j].kind;
						entries[j].tagID_MAYBE = e[j].tagId;
						entries[j].data = NULL;
						if (e[j].data > 0) {
							if (e[j].kind == 0) {
								const TagDisc * t = (const TagDisc *)(base + e[j].data);
								TagData * tag = (TagData *)Take(a, sizeof(TagData));
								memcpy(&tag->volume, t->volume, sizeof(tag->volume));
								tag->position = Vec(t->position);
								tag->marks.offset.p = IfSet(base, t->marks);
								tag->marks.count = t->markCount;
								tag->type = (eTAGTYPE)t->type;
								tag->idInMssnDat = t->idInMssnDat;
								tag->pointsAndNormal.p = IfSet(base, t->points);
								tag->secondVolume.p = IfSet(base, t->volume2);
								tag->matrix.p = IfSet(base, t->matrix);
								entries[j].data = (BinTagData *)tag;
							} else {
								entries[j].data = (BinTagData *)At(base, e[j].data);
							}
						}
					}
					lists[i].entries = entries;
				}
			}
			items = lists;
		}
		Header(out->tagLists, d->tagLists, items);
	}

	// the enemies: a record of the object, and its data (built for the kinds whose records have an offset)
	{
		void * items = NULL;
		if (d->enemies.offset > 0) {
			MissionRecord * recs = TakeArray<MissionRecord>(a, d->enemies.count);
			const EnemyDisc * e = (const EnemyDisc *)(base + d->enemies.offset);
			for (UINT i = 0; i < d->enemies.count; i++) {
				recs[i].kind = (UINT)e[i].kind;
				recs[i].testIndex = e[i].testIndex;
				recs[i].region = (MissionRegion *)IfSet(base, e[i].region);
				recs[i].count = (int)e[i].count;
				recs[i].data = (MissionRecordData *)IfSet(base, e[i].data);
				if (e[i].data > 0 && e[i].kind == 10) {
					RoutePoint * pts = TakeArray<RoutePoint>(a, e[i].count);
					const EnemyData10Disc * p = (const EnemyData10Disc *)(base + e[i].data);
					for (UINT j = 0; j < e[i].count; j++) {
						pts[j].position = Vec(p[j].position);
						pts[j].length = p[j].length;
						pts[j].frames = p[j].frames;
						pts[j].route = (D3DVECTOR *)IfSet(base, p[j].places);
					}
					recs[i].data = (MissionRecordData *)pts;
				} else if (e[i].data > 0 && e[i].kind == 0x10) {
					PathRecord * pts = TakeArray<PathRecord>(a, e[i].count);
					const EnemyData16Disc * p = (const EnemyData16Disc *)(base + e[i].data);
					for (UINT j = 0; j < e[i].count; j++) {
						pts[j].position = Vec(p[j].position);
						pts[j].angles.x = p[j].angles[0];
						pts[j].angles.y = p[j].angles[1];
						pts[j].angles.z = p[j].angles[2];
						pts[j].count = p[j].count;
						pts[j].points = (D3DVECTOR *)IfSet(base, p[j].points);
					}
					recs[i].data = (MissionRecordData *)pts;
				}
			}
			items = recs;
		}
		Header(out->enemies, d->enemies, items);
	}

	// the enemy paths: graphs of boxes
	{
		void * items = NULL;
		if (d->enemyPaths.offset > 0) {
			BoxGraph * graphs = TakeArray<BoxGraph>(a, d->enemyPaths.count);
			const EnemyPathDisc * g = (const EnemyPathDisc *)(base + d->enemyPaths.offset);
			for (UINT i = 0; i < d->enemyPaths.count; i++) {
				graphs[i].nodeCount = g[i].count;
				graphs[i].nodes = NULL;
				graphs[i].matrix = (float *)IfSet(base, g[i].matrix);
				if (g[i].nodes > 0) {
					GraphNode * nodes = TakeArray<GraphNode>(a, g[i].count);
					const GraphNodeDisc * n = (const GraphNodeDisc *)(base + g[i].nodes);
					for (UINT j = 0; j < g[i].count; j++) {
						for (int k = 0; k < 3; k++) {
							nodes[j].min[k] = n[j].min[k];
							nodes[j].max[k] = n[j].max[k];
						}
						nodes[j].center = Vec(n[j].center);
						nodes[j].linkCount = n[j].linkCount;
						nodes[j].links = (GraphLink *)IfSet(base, n[j].links);
					}
					graphs[i].nodes = nodes;
				}
			}
			items = graphs;
		}
		Header(out->enemyPaths_MAYBE, d->enemyPaths, items);
	}

	// lists whose items are plain
	Header(out->enemyGroupLists_MAYBE, d->enemyGroupLists, d->enemyGroupLists.offset > 0 ? BuildLists(a, base, d->enemyGroupLists, false) : NULL);
	Header(out->planeRegions, d->planeRegions, IfSet(base, d->planeRegions.offset));
	Header(out->portals_MAYBE, d->portals, IfSet(base, d->portals.offset));
	Header(out->teleporters, d->teleporters, IfSet(base, d->teleporters.offset));
	Header(out->boxRegionLists, d->boxRegionLists, d->boxRegionLists.offset > 0 ? BuildLists(a, base, d->boxRegionLists, false) : NULL);
	Header(out->pickupLists, d->pickupLists, d->pickupLists.offset > 0 ? BuildLists(a, base, d->pickupLists, false) : NULL);
	Header(out->objectLists, d->objectLists, d->objectLists.offset > 0 ? BuildLists(a, base, d->objectLists, false) : NULL);
	Header(out->stationaryCarsLists, d->stationaryCarsLists, d->stationaryCarsLists.offset > 0 ? BuildLists(a, base, d->stationaryCarsLists, false) : NULL);

	// the pedestrians: tables of effect records, whose path offsets are not set in the record the table ends with (kind
	// 0xFF); a record is built here with room for one more after the last, as the table ends at the first of kind 0xFF
	{
		void * items = NULL;
		if (d->pedestrianLists.offset > 0) {
			OffCnt * lists = TakeArray<OffCnt>(a, d->pedestrianLists.count);
			const ListDisc * l = (const ListDisc *)(base + d->pedestrianLists.offset);
			for (UINT i = 0; i < d->pedestrianLists.count; i++) {
				lists[i].offset.p = NULL;
				lists[i].count = l[i].count;
				if (l[i].items > 0) {
					EffectPathRecord * recs = TakeArray<EffectPathRecord>(a, l[i].count + 1);
					const EffectDisc * e = (const EffectDisc *)(base + l[i].items);
					for (UINT j = 0; j < l[i].count; j++) {
						recs[j].kind = e[j].kind;
						recs[j].variant = e[j].variant;
						recs[j].playOut_MAYBE = e[j].reserved;
						recs[j].count = e[j].pointCount;
						recs[j].path = (D3DVECTOR *)(e[j].path > 0 && (signed char)e[j].kind != -1 ? At(base, e[j].path) : NULL);
						memcpy(&recs[j].angles, e[j].rest, sizeof(recs[j].angles));
					}
					recs[l[i].count].kind = 0xFF;
					lists[i].offset.p = recs;
				}
			}
			items = lists;
		}
		Header(out->pedestrianLists, d->pedestrianLists, items);
	}

	// the talk characters
	{
		void * items = NULL;
		if (d->talkCharacters.offset > 0) {
			TalkCharacter * talks = TakeArray<TalkCharacter>(a, d->talkCharacters.count);
			const TalkDisc * t = (const TalkDisc *)(base + d->talkCharacters.offset);
			for (UINT i = 0; i < d->talkCharacters.count; i++) {
				memcpy(&talks[i], &t[i], offsetof(TalkCharacter, bounds2) + sizeof(talks[i].bounds2));
				talks[i].entries = (TalkEntry *)IfSet(base, t[i].entries);
				talks[i].entryCount = t[i].entryCount;
			}
			items = talks;
		}
		Header(out->talkCharacters, d->talkCharacters, items);
	}
	Header(out->graffitiSouls, d->graffitiSouls, IfSet(base, d->graffitiSouls.offset));

	// the challenge regions: lists of steps (the header's and the items' offsets are set whenever the count is)
	{
		void * items = NULL;
		if (d->challengeRegionLists.count > 0) {
			ChallengeSteps * lists = TakeArray<ChallengeSteps>(a, d->challengeRegionLists.count);
			const ListDisc * l = (const ListDisc *)(base + d->challengeRegionLists.offset);
			for (UINT i = 0; i < d->challengeRegionLists.count; i++) {
				lists[i].steps = NULL;
				lists[i].unused_0x04 = l[i].count;
				if (l[i].count > 0) {
					ChallengeStep * steps = TakeArray<ChallengeStep>(a, l[i].count);
					const ChallengeDisc * c = (const ChallengeDisc *)(base + l[i].items);
					for (UINT j = 0; j < l[i].count; j++) {
						memcpy(&steps[j], &c[j], offsetof(ChallengeStep, unused_0x0C) + sizeof(steps[j].unused_0x0C));
						steps[j].volumes = c[j].volumes.count > 0 ? (AreaVolume *)At(base, c[j].volumes.offset) : NULL;
						steps[j].volumeCount = c[j].volumes.count;
						steps[j].failVolumes = c[j].failVolumes.count > 0 ? (AreaVolume *)At(base, c[j].failVolumes.offset) : NULL;
						steps[j].failCount = c[j].failVolumes.count;
					}
					lists[i].steps = steps;
				}
			}
			items = lists;
		}
		Header(out->challengeRegionLists, d->challengeRegionLists, items);
	}
	Header(out->unused2, d->unused2, IfSet(base, d->unused2.offset));
	Header(out->exitNameRegions, d->exitNameRegions, IfSet(base, d->exitNameRegions.offset));
	Header(out->racePathLists, d->racePathLists, d->racePathLists.offset > 0 ? BuildLists(a, base, d->racePathLists, false) : NULL);
	Header(out->cameraRegions, d->cameraRegions, IfSet(base, d->cameraRegions.offset));

	// the player paths: routes of parts (graphs and targets) and the sections they block
	{
		void * items = NULL;
		if (d->playerPaths.count > 0) {
			Route * routes = TakeArray<Route>(a, d->playerPaths.count);
			const PlayerPathDisc * p = (const PlayerPathDisc *)(base + d->playerPaths.offset);
			for (UINT i = 0; i < d->playerPaths.count; i++) {
				routes[i].entries = NULL;
				routes[i].entryCount = p[i].parts.count;
				routes[i].sections = NULL;
				routes[i].sectionCount = p[i].sections.count;
				if (p[i].parts.count != 0) {
					RouteEntry * parts = TakeArray<RouteEntry>(a, p[i].parts.count);
					const PathPartDisc * q = (const PathPartDisc *)(base + p[i].parts.offset);
					for (UINT j = 0; j < p[i].parts.count; j++) {
						parts[j].type = (UINT)q[j].kind;
						parts[j].content = (void *)(size_t)q[j].data;   // as the file has it, for the kinds the old loader left alone
						switch (q[j].kind) {
						case 1: {
							const PathTargetDisc * t = (const PathTargetDisc *)At(base, q[j].data);
							RouteTarget * target = (RouteTarget *)Take(a, sizeof(RouteTarget));
							target->goalKind = t->goalKind;
							target->graphs = NULL;
							target->graphCount = (int)t->graphs.count;
							if (t->graphs.count > 0) {
								PathGraph * graphs = TakeArray<PathGraph>(a, t->graphs.count);
								const PathGraphDisc * g = (const PathGraphDisc *)(base + t->graphs.offset);
								for (UINT k = 0; k < t->graphs.count; k++) {
									BuildPathGraph(a, base, &graphs[k], &g[k]);
								}
								target->graphs = graphs;
							}
							parts[j].content = target;
							break;
						}
						case 0: {
							PathGraph * graph = (PathGraph *)Take(a, sizeof(PathGraph));
							BuildPathGraph(a, base, graph, (const PathGraphDisc *)At(base, q[j].data));
							parts[j].content = graph;
							break;
						}
						}
					}
					routes[i].entries = parts;
				}
				if (p[i].sections.count > 0) {
					SectionSource * sections = TakeArray<SectionSource>(a, p[i].sections.count);
					const PathSectionDisc * s = (const PathSectionDisc *)(base + p[i].sections.offset);
					for (UINT j = 0; j < p[i].sections.count; j++) {
						sections[j].kind = s[j].kind;
						sections[j].data = At(base, s[j].data);
					}
					routes[i].sections = sections;
				}
			}
			items = routes;
		}
		Header(out->playerPaths, d->playerPaths, items);
	}

	// the recordings: a table of the offsets of the player's state blocks that begin them
	{
		void * items = NULL;
		if (d->recordings.offset > 0) {
			SomePerPlayerObjMember ** table = TakeArray<SomePerPlayerObjMember *>(a, d->recordings.count);
			const UINT * offsets = (const UINT *)(base + d->recordings.offset);
			for (UINT i = 0; i < d->recordings.count; i++) {
				const PlayerRecordDisc * r = (const PlayerRecordDisc *)(base + offsets[i]);
				SomePerPlayerObjMember * m = (SomePerPlayerObjMember *)Take(a, sizeof(SomePerPlayerObjMember));
				m->state = r->state;
				m->startFlags_MAYBE = r->startFlags;
				m->startSpeed = r->startSpeed;
				m->startPosMaybe = Vec(r->startPos);
				m->startAngleX = r->startAngleX;
				m->startAngleMaybe = r->startAngleMaybe;
				m->startAngleZ = r->startAngleZ;
				m->movementState = r->movementState;
				m->recordOffset = r->recordOffset;
				m->inputRecord = (DWORD *)(base + offsets[i] + sizeof(PlayerRecordDisc));   // the input data follows the block
				m->path = (void *)(size_t)r->path;
				table[i] = m;
			}
			items = table;
		}
		Header(out->recordings, d->recordings, items);
	}
	Header(out->mapObjects, d->mapObjects, IfSet(base, d->mapObjects.offset));

	// the death warps: the offset of the sections is always set
	{
		void * items = NULL;
		if (d->deathWarps.offset > 0) {
			DeathWarpSource * warps = TakeArray<DeathWarpSource>(a, d->deathWarps.count);
			const DeathWarpDisc * w = (const DeathWarpDisc *)(base + d->deathWarps.offset);
			for (UINT i = 0; i < d->deathWarps.count; i++) {
				warps[i].id = w[i].id;
				warps[i].sections = (DeathWarpSection *)At(base, w[i].sections);
				warps[i].count = w[i].count;
				warps[i].unused_0x0C = w[i].unused_0x0C;
				warps[i].position = Vec(w[i].position);
				warps[i].section = w[i].section;
				warps[i].angles[0] = w[i].angles[0];
				warps[i].angles[1] = w[i].angles[1];
				warps[i].angles[2] = w[i].angles[2];
				warps[i].unused_0x2C = w[i].unused_0x2C;
			}
			items = warps;
		}
		Header(out->deathWarps, d->deathWarps, items);
	}
	Header(out->copSpawnCameras, d->copSpawnCameras, IfSet(base, d->copSpawnCameras.offset));
	Header(out->flagLists, d->flagLists, d->flagLists.offset > 0 ? BuildLists(a, base, d->flagLists, true) : NULL);
	Header(out->mysteryTapes, d->mysteryTapes, IfSet(base, d->mysteryTapes.offset));
	Header(out->deathBalls, d->deathBalls, IfSet(base, d->deathBalls.offset));
	// the character previews: the header is set only for a count above 0, and then every list's items are
	Header(out->characterPreviewLists, d->characterPreviewLists, d->characterPreviewLists.count > 0 ? BuildLists(a, base, d->characterPreviewLists, true) : NULL);
	if (d->characterPreviewLists.count > 0 && d->characterPreviewLists.offset == 0) {
		// (RebasePtr of an offset of 0 is the file's start; BuildLists read the lists from there as the old loader did)
	}

	// the commands
	BuildCmds(a, base, out->immediateCmds, d->immediateCmds);
	BuildCmds(a, base, out->listenerCmds, d->listenerCmds);
	BuildCmds(a, base, out->nonblockingCmds, d->nonblockingCmds);
	BuildCmds(a, base, out->blockingCmds, d->blockingCmds);
	{
		void * items = NULL;
		if (d->missionExits.offset > 0) {
			MissionExit * exits = TakeArray<MissionExit>(a, d->missionExits.count);
			const ExitDisc * x = (const ExitDisc *)(base + d->missionExits.offset);
			for (UINT i = 0; i < d->missionExits.count; i++) {
				exits[i].opcode = x[i].opcode;
				BuildArgs(exits[i].args, x[i].opcode, x[i].args, base);
			}
			items = exits;
		}
		Header(out->missionExits, d->missionExits, items);
	}
	return out;
}

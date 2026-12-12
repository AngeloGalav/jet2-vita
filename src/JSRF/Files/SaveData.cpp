/* JSRF Decompilation: JSRF/Files/SaveData.cpp
Save data and closely-related runtime data.
*/

#include <string.h>
#include <xtl.h>

#include "SaveData.hpp"
#include "../Event/Action.hpp"
#include "../Menu/RoboyMenuFull.hpp" // resetHighScores
#include "../../MUSASHI/MMath.hpp" // Random

// The 0x50-byte key in front of the scrambled save data. The checksum counts
// the set bits of the scrambled bytes in each of the eight lanes. The rotate
// bytes (sign is the direction, the low three bits of the magnitude the
// amount) are indexed by destination offset. The lane and bit tables are
// permutations of 0..7 that move bytes within each aligned group of eight and
// bits within each byte.
struct SSaveKey {
	DWORD         m_dwChecksum[8];
	unsigned char m_ucRotate[32];
	unsigned char m_ucLane[8];
	unsigned char m_ucBit[8];
};
extern unsigned g_stageIdToStageIndex[60];

// Address: 0x001EFC88
// Stage index by the last decimal digit of each half of a stage ID:
// (low word % 10) + (high word % 10) * 10. Unused entries are zero.
unsigned g_stageIdToStageIndex[60] = {
	1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	2, 3, 4, 5, 0, 0, 0, 0, 0, 0,
	6, 7, 8, 9, 10, 0, 0, 0, 0, 0,
	11, 12, 13, 14, 15, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

// Address: 0x001EFD78
// Soul IDs that Reset marks held, collected and spawned in a new save.
unsigned g_defaultHeldSouls[20] = {
	0, 1, 2, 3, 28, 29, 30, 31, 56, 57,
	58, 59, 84, 85, 86, 87, 112, 113, 114, 115
};

// Address: 0x001EFDC8
// Additional soul IDs that Reset spawns without marking collected or held.
unsigned g_defaultSpawnedSouls[40] = {
	4, 6, 9, 12, 15, 18, 22, 25, 33, 36,
	38, 41, 44, 46, 50, 53, 60, 63, 67, 69,
	72, 76, 79, 82, 92, 94, 97, 100, 102, 105,
	108, 110, 118, 122, 125, 128, 131, 133, 136, 138
};

// Address: 0x001EFE68
// Four tag selections, each containing one soul ID per tag size. Both players
// receive these same rows in ResetSelectedTags.
unsigned g_defaultSelectedTags[4][5] = {
	{0, 28, 56, 84, 112},
	{1, 29, 57, 85, 113},
	{2, 30, 58, 86, 114},
	{3, 31, 59, 87, 115}
};

// Address: 0x001EFEB8
// Initialized data in the original .data section.
char * g_unusedDebugStrings[62] = {
	"Mission Flag",
	"Chapter Flag",
	"Global Flag",
	"Riddle Tape Flag",
	"Chapter Number",
	"Player",
	"Graffiti Soul Appear",
	"Graffiti Soul Get",
	"Graffiti Soul Possess",
	"Trial",
	"BGM Enable",
	"Noize Tank 0-511",
	"Noize Tank 512-1023",
	"Timer",
	"Beat",
	"Corn",
	"Gum",
	"Combo",
	"Bis",
	"Soda",
	"Yoyo",
	"YoyoB",
	"Galam",
	"Sugar",
	"Cube",
	"LShocker",
	"PJam",
	"NTank",
	"Immortal",
	"HellMets",
	"Rapid99",
	"Pots",
	"Gouji",
	"TypeA",
	"Clutch",
	"Jazz",
	"TypeB",
	"ZeroBeat",
	"Dummy",
	"Garage Park",
	"Sibuya Terminal",
	"Sibuya Central Town",
	"Sibuya Dougen Slope",
	"Sibuya Hikage Street",
	"Kogane Rokkaku Hills",
	"Kogane Underground 1",
	"Kogane kibou Hills",
	"Kogane Underground 2",
	"Kogane Fortified Residence Area",
	"Benten 99 Street",
	"Benten Dinosaur Town",
	"Benten Stadium",
	"Benten Root 0",
	"Benten Farao Park",
	"Jet Graffiti",
	"Jet Tech",
	"Jet Dash",
	"Jet Flag",
	"Mission",
	"Chapter",
	"Global",
	0
};

// Eliminated by link time code generation (aliased with 0x000149D0)
UINT CSaveData::GetReturnChapterNo() {
	return m_SaveData.m_dwReturnChapterNo;
}

// Eliminated by link time code generation (aliased with 0x000149E0)
UINT CSaveData::GetReturnMissionNo() {
	return m_SaveData.m_dwReturnMissionNo;
}

// Address: 0x00039B50
// Status: matching
// The original has no default case: the unreachable default path loads the
// uninitialized lpFlags from its stack home, so this source must not give the
// switch a default (compiler warning C4701, as in the original). bCondition
// must be declared after dwIndex and dwList, and the shift must use dwIndex,
// or the registers differ (docs/smilebit.md).
BOOL CSaveData::CheckFlagCondition(DWORD dwCond) {
	UINT dwIndex = (dwCond >> 3) & 0xffff;
	DWORD dwList = dwCond & 7;
	BOOL bCondition = (dwCond >> 19) & 1;

	DWORD *lpFlags;
	if (dwList <= 3 && dwIndex < 0x200) {
		switch (dwList) {
			case eFLAGLIST_MISSION:
				lpFlags = this->m_dwMissionFlags;
				break;
			case eFLAGLIST_CHAPTER:
				lpFlags = this->m_SaveData.m_dwChapterFlags;
				break;
			case eFLAGLIST_GLOBAL:
				lpFlags = this->m_SaveData.m_dwGlobalFlags;
				break;
			case eFLAGLIST_SPECIAL:
				lpFlags = this->m_SaveData.m_dwSpecialFlags;
				break;
		}

		return (lpFlags[dwIndex >> 5] >> (dwIndex & 0x1f) & 1) == (DWORD)bCondition;
	}

	return FALSE;
}

// Address: 0x00039BE0
// Status: matching
// As in CheckFlagCondition the original has no default case (a second
// `cmp esi, 3` range check and an unreachable load of the uninitialized
// lpFlags, warning C4701). bCondition is declared last for the original
// registers.
void CSaveData::WriteStateFlag(DWORD dwFlagVal) {
	UINT dwIndex = (dwFlagVal >> 3) & 0xffff;
	DWORD dwList = dwFlagVal & 7;
	BOOL bCondition = (dwFlagVal >> 19) & 1;

	DWORD *lpFlags;
	if (dwList < 4 && dwIndex < 0x200) {
		switch (dwList) {
			case eFLAGLIST_MISSION:
				lpFlags = this->m_dwMissionFlags;
				break;
			case eFLAGLIST_CHAPTER:
				lpFlags = this->m_SaveData.m_dwChapterFlags;
				break;
			case eFLAGLIST_GLOBAL:
				lpFlags = this->m_SaveData.m_dwGlobalFlags;
				break;
			case eFLAGLIST_SPECIAL:
				lpFlags = this->m_SaveData.m_dwSpecialFlags;
				break;
		}

		UINT bit = 1 << (dwIndex & 0x1f);
		lpFlags[dwIndex >> 5] &= ~bit;
		if (bCondition) {
			lpFlags[dwIndex >> 5] |= bit;
		}
	}
}

// Address: 0x00039C70
// Status: matching
void CSaveData::IncreaseChapter() {
	this->m_SaveData.m_dwReturnChapterNo++;
}

// Address: 0x00039C80
// Status: matching
void CSaveData::SetReturnMissionNo(DWORD dwVal) {
	this->m_SaveData.m_dwReturnMissionNo = dwVal;
}

// Address: 0x00039C90
// Status: matching
void CSaveData::SetSpawnPosIndex(DWORD dwVal) {
	this->m_SaveData.m_dwSpawnPosIndex = dwVal;
}

// Address: 0x00039CA0
// Status: matching
DWORD CSaveData::GetSpawnPosIndex() {
	return this->m_SaveData.m_dwSpawnPosIndex;
}

// Address: 0x00039CB0
// Status: matching
void CSaveData::UnlockCharacter(ePLAYERCHARID CharId) {
	if ((unsigned)CharId < 0x20) {
		m_SaveData.m_dwUnlockedChars |= 1 << CharId;
		g_lpActMan->SetGlobal((eGLOBAL)(CharId + eGLOBAL_SOMESTAMINA_BASE), 0xffffffff);
	}
}

// Address: 0x00039CF0
// Status: matching
void CSaveData::LockCharacter(ePLAYERCHARID CharId) {
	if ((unsigned)CharId < 0x20) {
		m_SaveData.m_dwUnlockedChars &= ~(1 << CharId);
	}
}

// Address: 0x00039D10
// Status: matching
BOOL CSaveData::IsCharacterUnlocked(ePLAYERCHARID CharId) {
	if ((unsigned)CharId < 0x20 && (m_SaveData.m_dwUnlockedChars & (1 << CharId))) {
		return TRUE;
	}

	return FALSE;
}

// Address: 0x00039D40
// Status: matching
BOOL CSaveData::CheckFlagConditions(DWORD * lpdwConds, DWORD dwCount) {
	for (int i = 0; i < dwCount; i++) {
		if (CheckFlagCondition(lpdwConds[i]) == 0) {
			return FALSE;
		}
	}

	return TRUE;
}

// Address: 0x00039D80
// Status: matching
void CSaveData::WriteStateFlags(DWORD * lpdwWrites, DWORD dwCount) {
	for (int i = 0; i < dwCount; i++) {
		WriteStateFlag(lpdwWrites[i]);
	}
}

// Address: 0x00039DB0
// Status: matching
BOOL CSaveData::CheckFlagConditionUnpacked(eFLAGLIST FlagList, DWORD dwIndex) {
	return CheckFlagCondition((dwIndex & 0xffff | 0x10000) << 3 | FlagList & 7);
}

// Address: 0x00039DE0
// Status: matching
void CSaveData::WriteStateFlagUnpacked(eFLAGLIST FlagList, DWORD dwIndex, DWORD dwVal) {
	WriteStateFlag(((dwVal & 1) << 0x10 | dwIndex & 0xffff) << 3 | FlagList & 7);
}

// Address: 0x00039E10
// Status: matching
void CSaveData::SetSoulSpawned(DWORD dwSoulId) {
	if (dwSoulId < 0x100) {
		this->m_SaveData.m_dwSpawnedSouls[dwSoulId >> 5] |= 1 << (dwSoulId & 0x1F);
	}
}

// Address: 0x00039E40
// Status: matching
BOOL CSaveData::GetSoulSpawned(DWORD dwSoulId) {
	if (dwSoulId < 0x100 &&
		(m_SaveData.m_dwSpawnedSouls[dwSoulId >> 5] &
		(1 << (dwSoulId & 0x1F)))) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x00039E80
// Status: matching
void CSaveData::SetSoulCollected(DWORD dwSoulId) {
	if (dwSoulId < 0x100) {
		this->m_SaveData.m_dwCollectedSouls[dwSoulId >> 5] |= 1 << (dwSoulId & 0x1F);
		this->m_SaveData.m_dwHeldSouls[dwSoulId >> 5] |= 1 << (dwSoulId & 0x1F);
	}
}

// Address: 0x00039EB0
// Status: matching
BOOL CSaveData::GetSoulHeld(DWORD dwSoulId) {
	if (dwSoulId < 0x100 &&
		(m_SaveData.m_dwHeldSouls[dwSoulId >> 5] &
		(1 << (dwSoulId & 0x1F)))) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x00039EF0
// Status: matching
BOOL CSaveData::IsSoulSpawnedUncollected(DWORD dwSoulId) {
	if (dwSoulId < 0x100) {
		DWORD soulBit = 1 << (dwSoulId & 0x1f);
		BOOL isUncollected = ~(m_SaveData.m_dwCollectedSouls[dwSoulId >> 5] & soulBit);
		BOOL isSpawned = m_SaveData.m_dwSpawnedSouls[dwSoulId >> 5] & soulBit;

		if (isUncollected & isSpawned) {
			return TRUE;
		}
	}

	return FALSE;
}

// Address: 0x00039F40
// Status: matching
void CSaveData::ClearHeldSouls() {
	for (int i = 0; i < 8; i++) {
		m_SaveData.m_dwHeldSouls[i] = 0;
	}
}

// Address: 0x00039F60
// Status: matching
void CSaveData::RestoreHeldSouls() {
	for (int i = 0; i < 8; i++) {
		m_SaveData.m_dwHeldSouls[i] = m_SaveData.m_dwCollectedSouls[i];
	}
}

// Address: 0x00039FD0
// Status: matching
DWORD CSaveData::GetSoulCount() {
	DWORD count = 0;
	for (int i = 0; i < 8; i++) {
		DWORD bits = m_SaveData.m_dwHeldSouls[i];
		int bit = 0;

		for (int j = 0; j < 4; j++) {
			if (bits & (1 << (bit + 0))) count++;
			if (bits & (1 << (bit + 1))) count++;
			if (bits & (1 << (bit + 2))) count++;
			if (bits & (1 << (bit + 3))) count++;
			if (bits & (1 << (bit + 4))) count++;
			if (bits & (1 << (bit + 5))) count++;
			if (bits & (1 << (bit + 6))) count++;
			if (bits & (1 << (bit + 7))) count++;

			bit += 8;
		}
	}

	return count;
}

// Address: 0x0003A0A0
// Status: matching
DWORD CSaveData::GetTotalSoulsInStage(DWORD dwStageId) {
	DWORD stageIndex =
		g_stageIdToStageIndex[
			(dwStageId & 0xFFFF) % 10 +
			((dwStageId >> 16) % 10) * 10
		];

	DWORD count = 0;
	for (DWORD soulId = 0; soulId < 256; soulId++)
	{
		if (g_soullIdToStageIndex[soulId] == stageIndex)
		{
			count++;
		}
	}

	return count;
}

// Address: 0x0003A130
// Status: matching
// The soul index is written i * 32 + bit with i counting words; a running
// soul-id loop variable (i += 32) lets the compiler strength-reduce the table
// address, which the original does not.
DWORD CSaveData::GetHeldSoulsInStage(DWORD dwStageId) {
	DWORD dwStageIndex = g_stageIdToStageIndex[
		(dwStageId & 0xffff) % 10 + ((dwStageId >> 0x10) % 10) * 10
	];

	DWORD count = 0;
	for (UINT i = 0; i < 8; i++) {
		DWORD bits = m_SaveData.m_dwHeldSouls[i];
		for (UINT bit = 0; bit < 32; bit += 8) {
			if ((bits & (1 << (bit + 0))) && g_soullIdToStageIndex[i * 32 + bit + 0] == dwStageIndex) count++;
			if ((bits & (1 << (bit + 1))) && g_soullIdToStageIndex[i * 32 + bit + 1] == dwStageIndex) count++;
			if ((bits & (1 << (bit + 2))) && g_soullIdToStageIndex[i * 32 + bit + 2] == dwStageIndex) count++;
			if ((bits & (1 << (bit + 3))) && g_soullIdToStageIndex[i * 32 + bit + 3] == dwStageIndex) count++;
			if ((bits & (1 << (bit + 4))) && g_soullIdToStageIndex[i * 32 + bit + 4] == dwStageIndex) count++;
			if ((bits & (1 << (bit + 5))) && g_soullIdToStageIndex[i * 32 + bit + 5] == dwStageIndex) count++;
			if ((bits & (1 << (bit + 6))) && g_soullIdToStageIndex[i * 32 + bit + 6] == dwStageIndex) count++;
			if ((bits & (1 << (bit + 7))) && g_soullIdToStageIndex[i * 32 + bit + 7] == dwStageIndex) count++;
		}
	}

	return count;

}

// Address: 0x0003A2B0
// Status: matching
BOOL CSaveData::GetSoulCollectedByType(eTAGTYPE Type, DWORD dwIndex) {
	DWORD id = Type * 0x1C + dwIndex;
	if (id < 0x100 &&
		(m_SaveData.m_dwCollectedSouls[id >> 5] &
		(1 << (id & 0x1F)))) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0003A2F0
// Status: matching
void CSaveData::SetUnusedPerStageBitmask(DWORD dwStageId, DWORD dwIndex) {
	DWORD dwStageIndex = g_stageIdToStageIndex[
		(dwStageId & 0xffff) % 10 + ((dwStageId >> 0x10) % 10) * 10
	];
	DWORD *lpBitmask = &this->m_SaveData.m_dwUnusedPerStageBitmask[dwStageIndex];
	*lpBitmask = *lpBitmask | 1 << dwIndex;
}

// Address: 0x0003A340
// Status: matching
int CSaveData::GetTagState(DWORD dwStageId, DWORD dwTagIndex, BOOL bRivalTag) {
	if (dwTagIndex != 0xffffffff && dwTagIndex < 0x50) {
		DWORD dwStageIndex = g_stageIdToStageIndex[
			(dwStageId & 0xffff) % 10 + ((dwStageId >> 0x10) % 10) * 10
		];
		return this->m_SaveData.m_dwTagState[dwStageIndex][dwTagIndex][bRivalTag];
	}
	return -1;
}

// Address: 0x0003A3A0
// Status: matching
void CSaveData::SetTagState(DWORD dwStageId, DWORD dwTagIndex, BOOL bRivalTag, DWORD dwVal) {
	if (dwTagIndex != 0xffffffff && dwTagIndex < 0x50) {
		DWORD dwStageIndex = g_stageIdToStageIndex[
			(dwStageId & 0xffff) % 10 + ((dwStageId >> 0x10) % 10) * 10
		];
		this->m_SaveData.m_dwTagState[dwStageIndex][dwTagIndex][bRivalTag] = dwVal;
	}
}

// Address: 0x0003A400
// Status: matching
// The ten-field replication is a loop (fully unrolled by the compiler). The
// equivalent single OR expression compiles to the same instructions but with
// dwTagIndex in edi and the tag state in ebx instead of ebx and esi.
void CSaveData::SetTagCovered(DWORD dwStageId, DWORD dwTagIndex, BOOL bRivalTag, DWORD dwGangOrPlayer) {
	if (dwTagIndex != 0xffffffff) {
		DWORD dwGangBits = dwGangOrPlayer & 7;

		// copy dwGangBits into each of the ten 3-bit fields of the tag state
		DWORD dwTagState = 0;
		for (int i = 0; i < 10; i++) dwTagState = (dwTagState << 3) | dwGangBits;

		DWORD dwStageIndex = g_stageIdToStageIndex[
			(dwStageId & 0xffff) % 10 + ((dwStageId >> 0x10) % 10) * 10
		];
		this->m_SaveData.m_dwTagState[dwStageIndex][dwTagIndex][bRivalTag] = dwTagState;
	}
}

// Address: 0x0003A4A0
// Status: matching
// port: the volumes and the shuffle are jsrf.ini's too (host/window.cpp's HostSoundSetting), where the launcher sets
// them: what a menu sets goes there as well, and what is there is the setting whatever the save has.
extern "C" int HostSoundSetting(int which);
extern "C" void HostSoundSettingSet(int which, int value);

void CSaveData::SetVolumeSettings(float fVolMusic, float fVolSfx) {
	this->m_SaveData.m_Settings.m_fVolumeMusic = fVolMusic;
	this->m_SaveData.m_Settings.m_fVolumeSfx = fVolSfx;
	HostSoundSettingSet(0, (int)(fVolMusic * 100.0f + 0.5f));
	HostSoundSettingSet(1, (int)(fVolSfx * 100.0f + 0.5f));

}

// Address: 0x0003A4C0
// Status: matching
void CSaveData::GetVolumeSettings(float * lpfOutMusic, float * lpfOutSfx) {
	*lpfOutMusic = m_SaveData.m_Settings.m_fVolumeMusic;
	*lpfOutSfx = m_SaveData.m_Settings.m_fVolumeSfx;
	if (HostSoundSetting(0) >= 0) *lpfOutMusic = HostSoundSetting(0) / 100.0f;
	if (HostSoundSetting(1) >= 0) *lpfOutSfx = HostSoundSetting(1) / 100.0f;
}

// Address: 0x0003A4E0
// Status: matching
void CSaveData::SetRumbleEnabled(BOOL bVal) {
	this->m_SaveData.m_Settings.m_bRumbleEnabled = bVal;
}

// Address: 0x0003A4F0
// Status: matching
BOOL CSaveData::GetRumbleEnabled() {
	return m_SaveData.m_Settings.m_bRumbleEnabled;
}

// Stores the soundtrack mode in a reserved settings word, preserving the save-data layout.
void CSaveData::SetMusicShuffle(DWORD mode) {
	if (mode > 2) mode = 0;
	this->m_SaveData.m_Settings.m_dwUnused[0] = mode;
	HostSoundSettingSet(2, (int)mode);
}

DWORD CSaveData::GetMusicShuffle() {
	DWORD mode = this->m_SaveData.m_Settings.m_dwUnused[0];
	if (HostSoundSetting(2) >= 0) mode = (DWORD)HostSoundSetting(2);
	return mode <= 2 ? mode : 0;
}

// Address: 0x0003A500
// Status: matching
void CSaveData::SetGarageMusic(DWORD dwSongId) {
	this->m_SaveData.m_dwGarageMusic = dwSongId;
}

// Address: 0x0003A510
// Status: matching
DWORD CSaveData::GetGarageMusic() {
	return m_SaveData.m_dwGarageMusic;
}

// Address: 0x0003A520
// Status: matching
void CSaveData::SetUnusedBitfield(DWORD dwIndex) {
	if (dwIndex < 0x100) {
		this->m_SaveData.m_dwUnusedBitfield[dwIndex >> 5] |= 1 << (dwIndex & 0x1f);
	}
}

// Address: 0x0003A550
// Status: matching
void CSaveData::SetMiscObjective(DWORD dwIndex) {
	if (dwIndex < 0x400) {
		this->m_SaveData.m_dwMiscObjectives[dwIndex >> 5] |= 1 << (dwIndex & 0x1f);
	}
}

// Address: 0x0003A580
// Status: matching
BOOL CSaveData::GetMiscObjective(DWORD dwIndex) {
	if (dwIndex < 0x400 &&
		(m_SaveData.m_dwMiscObjectives[dwIndex >> 5] &
		(1 << (dwIndex & 0x1F)))) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0003A5C0
// Status: matching
DWORD CSaveData::CountMiscObjectives() {
	DWORD count = 0;
	for (int i = 0; i < 32; i++) {
		DWORD bits = m_SaveData.m_dwMiscObjectives[i];
		int bit = 0;

		for (int j = 0; j < 4; j++) {
			if (bits & (1 << (bit + 0))) count++;
			if (bits & (1 << (bit + 1))) count++;
			if (bits & (1 << (bit + 2))) count++;
			if (bits & (1 << (bit + 3))) count++;
			if (bits & (1 << (bit + 4))) count++;
			if (bits & (1 << (bit + 5))) count++;
			if (bits & (1 << (bit + 6))) count++;
			if (bits & (1 << (bit + 7))) count++;

			bit += 8;
		}
	}

	return count;
}

// Address: 0x0003A690
// Status: matching
// The two switch arms are identical but separate in the original (one per
// comparison direction, as in AddHighScore). The score pointer is formed before
// the output is cleared, or the clear moves ahead of the index computation.
BOOL CSaveData::GetHighScore(DWORD dwStageId, eTESTRUN Type, DWORD dwRank, STestRunScoreUnpacked * lpOut) {
	DWORD dwStageIndex = g_stageIdToStageIndex[
		(dwStageId & 0xffff) % 10 + ((dwStageId >> 0x10) % 10) * 10
	];

	sdData::sdTestRunScore *lpScore = &m_SaveData.m_HighScores[dwStageIndex][Type][dwRank];

	memset(lpOut, 0, sizeof *lpOut);

	switch (Type) {
		case eTESTRUN_GRAFFITI:
		case eTESTRUN_DASH:
		case eTESTRUN_FLAG:
			lpOut->m_dwScore = lpScore->m_dwScore;
			break;
		case eTESTRUN_TECH:
			lpOut->m_dwScore = lpScore->m_dwScore;
	}

	lpOut->m_Character   = (ePLAYERCHARID)lpScore->m_ucCharacter;
	lpOut->m_dwScoreRank = lpScore->m_ucScoreRank;
	lpOut->m_dwTimeRank  = lpScore->m_ucTimeRank;
	return m_bMostRecentHighScore[dwStageIndex][Type][dwRank];
}

// Address: 0x0003A750
// Status: matching
void CSaveData::IncreaseTimer(eTIMER Timer) {
	switch (Timer) {
		case eTIMER_DEATHBALLPRACTICE:
			this->m_dwDeathBallPracticeTimer++;
			return;
		case eTIMER_CLUTCH:
			this->m_SaveData.m_dwClutchTimer++;
			return;
		case eTIMER_UNUSED:
			this->m_SaveData.m_dwUnusedTimer++;
			return;
	}
}

// Address: 0x0003A780
// Status: matching
DWORD CSaveData::GetTimer(eTIMER Timer) {
	switch (Timer) {
		case eTIMER_DEATHBALLPRACTICE:
			return this->m_dwDeathBallPracticeTimer;
		case eTIMER_CLUTCH:
			return this->m_SaveData.m_dwClutchTimer;
		case eTIMER_UNUSED:
			return this->m_SaveData.m_dwUnusedTimer;
		default:
			return 0;
	}
}

// Address: 0x0003A7B0
// Status: matching
void CSaveData::SetTimer(eTIMER Timer, DWORD dwFrames) {
	switch (Timer) {
		case eTIMER_DEATHBALLPRACTICE:
			this->m_dwDeathBallPracticeTimer = dwFrames;
			return;
		case eTIMER_CLUTCH:
			this->m_SaveData.m_dwClutchTimer = dwFrames;
			return;
		case eTIMER_UNUSED:
			this->m_SaveData.m_dwUnusedTimer = dwFrames;
			return;
		default:
			return;
	}
}

// Address: 0x0003A7F0
// Status: matching
void CSaveData::SetSelectedTag(DWORD dwGangOrPlayer, eTAGTYPE Type, DWORD dwTagId, BOOL bMultiplayer) {
	this->m_dwSelectedTags[bMultiplayer][dwGangOrPlayer][Type] = dwTagId;
}

// Address: 0x0003A820
// Status: matching
DWORD CSaveData::GetSelectedTag(DWORD dwGangOrPlayer, eTAGTYPE Type, BOOL bMultiplayer) {
	return m_dwSelectedTags[bMultiplayer][dwGangOrPlayer][Type];
}

// Address: 0x0003A840
// Status: matching
void CSaveData::SetCustomTagSelected(DWORD dwGangOrPlayer, eTAGTYPE Type, BOOL active, BOOL bMultiplayer) {
	this->m_bCustomTagSelected[bMultiplayer][dwGangOrPlayer][Type] = active;
}

// Address: 0x0003A870
// Status: matching
BOOL CSaveData::GetCustomTagSelected(DWORD dwGangOrPlayer, eTAGTYPE Type, BOOL bMultiplayer) {
	return m_bCustomTagSelected[bMultiplayer][dwGangOrPlayer][Type];
}

// Address: 0x0003A890
// Status: matching
void CSaveData::SetEventSeen(DWORD dwEventId) {
	if (dwEventId < 0x200) {
		this->m_SaveData.m_dwEventsSeen[dwEventId >> 5] |= (1 << (dwEventId & 0x1F));
	}
}

// Address: 0x0003A8C0
// Status: matching
BOOL CSaveData::GetEventSeen(DWORD dwEventId) {
	if (dwEventId < 0x200 &&
		(m_SaveData.m_dwEventsSeen[dwEventId >> 5] &
		(1 << (dwEventId & 0x1F)))) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0003A900
// Status: matching
void CSaveData::IncreasePlaytime() {
	this->m_SaveData.m_dwPlaytimeFrames++;
}

// Address: 0x0003A910
// Status: matching
DWORD CSaveData::GetSaveDataSize() {
	// The key, the save data, and 8 more bytes (why extra?)
	return sizeof(SSaveKey) + sizeof this->m_SaveData + 0x8;
}

// Address: 0x0003A920
// Status: matching
// The bit permutation is a loop (unrolled by VC7, computed in 32 bits before the bounds
// check, with key.m_ucBit[7..4] hoisted to stack temporaries); written as one expression
// it is sunk into the if and narrowed to byte operations.
BOOL CSaveData::Decode(void * lpvSaveData) {
	SSaveKey key = *(SSaveKey *)lpvSaveData;
	BYTE * lpbData = (BYTE *)lpvSaveData + sizeof(SSaveKey);
	DWORD adwChecksum[8];
	memset(adwChecksum, 0, sizeof adwChecksum);

	// Decrypt into scratch space
	UINT i = 0;
	do {
		UINT dwLane = i & 7;
		UINT dwDest = key.m_ucLane[dwLane] + (i >> 3) * 8;
		UINT dwByte = lpbData[i];

		if (dwByte & 0x01) adwChecksum[dwLane]++;
		if (dwByte & 0x02) adwChecksum[dwLane]++;
		if (dwByte & 0x04) adwChecksum[dwLane]++;
		if (dwByte & 0x08) adwChecksum[dwLane]++;
		if (dwByte & 0x10) adwChecksum[dwLane]++;
		if (dwByte & 0x20) adwChecksum[dwLane]++;
		if (dwByte & 0x40) adwChecksum[dwLane]++;
		if (dwByte & 0x80) adwChecksum[dwLane]++;

		char cRot = key.m_ucRotate[dwDest & 0x1f];
		int nAmount = cRot;
		if (cRot < 0) nAmount = -nAmount;
		nAmount &= 7;
		UINT dwRotated;
		if (cRot < 0) {
			dwRotated = (dwByte >> (8 - nAmount)) | ((dwByte << nAmount) & 0xff);
		} else {
			dwRotated = ((dwByte << (8 - nAmount)) & 0xff) | (dwByte >> nAmount);
		}

		UINT dwOut = 0;
		for (UINT k = 0; k < 8; k++) {
			dwOut = (dwOut << 1) | (dwRotated >> key.m_ucBit[7 - k] & 1);
		}
		if (dwDest < sizeof(sdData) + 8) {
			g_scratchPad.whole[dwDest] = (BYTE)dwOut;
		}
		i++;
	} while (i < sizeof(sdData) + 8);

	// Verify against key
	for (i = 0; i < 8; i++) {
		if (adwChecksum[i] != key.m_dwChecksum[i]) {
			return TRUE;
		}
	}

	// Load in from scratch space
	m_SaveData = g_scratchPad.saveData;

	// Unpack selected tags
	for (i = 0; i < 5; i++) {
		m_dwSelectedTags[0][0][i] = m_SaveData.m_dwSelectedTags[i];
		m_bCustomTagSelected[0][0][i] = m_SaveData.m_dwCustomTagSelected[i];
	}

	return FALSE;

}

// Address: 0x0003AB60
// Status: matching
void CSaveData::Encode(void * lpvOutSaveData) {
	UINT i;
	BYTE * lpbData = (BYTE *)lpvOutSaveData + sizeof(SSaveKey);
	// Pack up selected tags
	for (i = 0; i < 5; i++) {
		m_SaveData.m_dwSelectedTags[i] = m_dwSelectedTags[0][0][i];
		m_SaveData.m_dwCustomTagSelected[i] = m_bCustomTagSelected[0][0][i];
	}

	SSaveKey key;

	// Fill first part of key with zeros
	memset(key.m_dwChecksum, 0, sizeof key.m_dwChecksum);

	// Fill second part with random bytes
	for (i = 0; i < 0x20; i++) {
		key.m_ucRotate[i] = (BYTE)Random();
	}

	// Start from the identity permutations
	for (i = 0; i < 8; i++) {
		key.m_ucLane[i] = (BYTE)i;
		key.m_ucBit [i] = (BYTE)i;
	}

	// Randomly swap values in first half of third part
	for (i = 0; i < 8; i++) {
		UINT dwSwap = Random() >> 8 & 7;
		BYTE ucTemp = key.m_ucLane[i];
		key.m_ucLane[i] = key.m_ucLane[dwSwap];
		key.m_ucLane[dwSwap] = ucTemp;
	}

	// Randomly swap values in second half of third part
	for (i = 0; i < 8; i++) {
		UINT dwSwap = Random() >> 8 & 7;
		BYTE ucTemp = key.m_ucBit[i];
		key.m_ucBit[i] = key.m_ucBit[dwSwap];
		key.m_ucBit[dwSwap] = ucTemp;
	}

	// Write out a gross scrambled version of the save data
	i = 0;
	do {
		UINT dwLane = i & 7;
		UINT dwSource = key.m_ucLane[dwLane] + (i >> 3) * 8;
		UINT dwByte;
		if (dwSource < sizeof(sdData) + 8) {
			dwByte = *((BYTE *)&m_SaveData + dwSource);
		} else {
			dwByte = 0;
		}

		UINT dwPermuted = 0;
		for (UINT k = 0; k < 8; k++) {
			dwPermuted |= (dwByte >> k & 1) << key.m_ucBit[k];
		}

		char cRot = key.m_ucRotate[dwSource & 0x1f];
		int nAmount = cRot;
		if (cRot < 0) nAmount = -nAmount;
		nAmount &= 7;
		UINT dwRotated;
		if (cRot < 0) {
			dwRotated = ((dwPermuted << (8 - nAmount)) & 0xff) | (dwPermuted >> nAmount);
		} else {
			dwRotated = (dwPermuted >> (8 - nAmount)) | ((dwPermuted << nAmount) & 0xff);
		}

		if (dwRotated & 0x01) key.m_dwChecksum[dwLane]++;
		if (dwRotated & 0x02) key.m_dwChecksum[dwLane]++;
		if (dwRotated & 0x04) key.m_dwChecksum[dwLane]++;
		if (dwRotated & 0x08) key.m_dwChecksum[dwLane]++;
		if (dwRotated & 0x10) key.m_dwChecksum[dwLane]++;
		if (dwRotated & 0x20) key.m_dwChecksum[dwLane]++;
		if (dwRotated & 0x40) key.m_dwChecksum[dwLane]++;
		if (dwRotated & 0x80) key.m_dwChecksum[dwLane]++;

		lpbData[i] = (BYTE)dwRotated;
		i++;
	} while (i < sizeof(sdData) + 8);

	// Write out the key up front
	*(SSaveKey *)lpvOutSaveData = key;

}

// Address: 0x0003AE00
// Status: matching
void CSaveData::GetSaveDescription(SSaveDescription * lpOutDesc) {
	if (!lpOutDesc) return;

	lpOutDesc->m_dwChapter = m_SaveData.m_dwReturnChapterNo;
	lpOutDesc->m_dwPlaytimeSeconds = m_SaveData.m_dwPlaytimeFrames / 60;
}

// Address: 0x0003AE20
// Status: matching
// As in CheckFlagCondition the switch has no default: on an unknown list lpFlags
// is uninitialized (C4701, as in the original) and the compiler gives it the
// argument's stack slot as its home, so the default path clears 16 dwords at
// the address passed in. The parameter is a list-or-pointer union.
void CSaveData::ClearStateFlags(DWORD FlagList) {
	DWORD * lpFlags;
	switch (FlagList) {
		case eFLAGLIST_MISSION:
			lpFlags = m_dwMissionFlags;
			break;
		case eFLAGLIST_CHAPTER:
			lpFlags = m_SaveData.m_dwChapterFlags;
			break;
		case eFLAGLIST_GLOBAL:
			lpFlags = m_SaveData.m_dwGlobalFlags;
			break;
		case eFLAGLIST_SPECIAL:
			lpFlags = m_SaveData.m_dwSpecialFlags;
			break;
	}
	for (int i = 0; i < 16; i++) lpFlags[i] = 0;

}

// Address: 0x0003AEA0
// Status: matching
void CSaveData::ResetTimer(eTIMER Timer) {
	switch (Timer) {
		case eTIMER_DEATHBALLPRACTICE:
			m_dwDeathBallPracticeTimer = 0;
			return;
		case eTIMER_CLUTCH:
			m_SaveData.m_dwClutchTimer = 0;
			return;
		case eTIMER_UNUSED:
			m_SaveData.m_dwUnusedTimer = 0;
			return;
		default:
			return;
	}
}

// Address: 0x0003AED0
// Status: matching
// Quality: stand-in (the default volumes stored as the bits of a float local through DWORD casts)
// The default volumes go through one float local whose bits are copied (the
// original stores 0.85f, loads it, then reuses the same stack slot for 1.0f).
// A call to SetVolumeSettings, an inline copy of it or plain float stores all
// give different code: a call, or immediate stores. The soul loops are plain
// loops (VC7 unrolls them by ten) with the word index and bit computed first;
// the spawned/collected/held statement order decides which array is kept in a
// register. The tech high score is indexed with j (known to be 1 in that case),
// which keeps the (4i + 1) * 5 + k row computation separate from the pointer
// the other stores use.
void CSaveData::Reset() {
	memset(&m_SaveData, 0, sizeof m_SaveData);
	m_SaveData.m_dwReturnChapterNo = 0;
	m_SaveData.m_dwPlaytimeFrames = 0;
	m_SaveData.m_dwUnlockedChars = 0x46;

	// Clear flags
	for (int i = 0; i < 16; i++) {
		m_dwMissionFlags[i] = 0;
		m_SaveData.m_dwChapterFlags[i] = 0;
		m_SaveData.m_dwGlobalFlags[i] = 0;
		m_SaveData.m_dwSpecialFlags[i] = 0;
	}

	// Clear spawned and collected souls
	for (int i = 0; i < 8; i++) {
		m_SaveData.m_dwSpawnedSouls[i] = 0;
		m_SaveData.m_dwCollectedSouls[i] = 0;
		m_SaveData.m_dwHeldSouls[i] = 0;
	}

	// Set held souls to default values
	// (they're also marked as spawned and collected)
	for (UINT i = 0; i < 20; i++) {
		DWORD dwSoulId = g_defaultHeldSouls[i];
		DWORD dwWord = dwSoulId >> 5;
		DWORD dwBit = 1 << (dwSoulId & 0x1f);
		m_SaveData.m_dwSpawnedSouls[dwWord] |= dwBit;
		m_SaveData.m_dwCollectedSouls[dwWord] |= dwBit;
		m_SaveData.m_dwHeldSouls[dwWord] |= dwBit;
	}

	// Set spawned souls to default values
	for (UINT i = 0; i < 40; i++) {
		DWORD dwSoulId = g_defaultSpawnedSouls[i];
		DWORD dwWord = dwSoulId >> 5;
		DWORD dwBit = 1 << (dwSoulId & 0x1f);
		m_SaveData.m_dwSpawnedSouls[dwWord] |= dwBit;
	}

	for (int i = 0; i < 16; i++) {
		m_SaveData.m_dwUnusedPerStageBitmask[i] = 0;
	}

	// Clear sprayed tags
	for (int i = 0; i < 16; i++) {
		for (int j = 0; j < 80; j++) {
			m_SaveData.m_dwTagState[i][j][0] = 0xffffffff;
			m_SaveData.m_dwTagState[i][j][1] = 0xffffffff;
		}
	}

	// Clear settings
	float fVolume = 0.85f;
	*(DWORD *)&m_SaveData.m_Settings.m_fVolumeMusic = *(DWORD *)&fVolume;
	fVolume = 1.0f;
	*(DWORD *)&m_SaveData.m_Settings.m_fVolumeSfx = *(DWORD *)&fVolume;
	m_SaveData.m_Settings.m_bRumbleEnabled = TRUE;
	m_SaveData.m_dwGarageMusic = 0x1e;

	// Clear misc. objectives
	for (int i = 0; i < 32; i++) {
		m_SaveData.m_dwMiscObjectives[i] = 0;
	}

	// Set default test run high scores
	for (UINT i = 0; i < 16; i++) {
		for (UINT j = 0; j < 4; j++) {
			UINT k = 0;
			for (DWORD dwScore = 198000; dwScore < 216000; dwScore += 3600) {
				switch (j) {
					case eTESTRUN_TECH:
						m_SaveData.m_HighScores[i][j][k].m_dwScore = 5 - k;
						break;
					default:
						m_SaveData.m_HighScores[i][j][k].m_dwScore = dwScore;
						break;
				}
				m_SaveData.m_HighScores[i][j][k].m_ucCharacter = (unsigned char)k;
				m_SaveData.m_HighScores[i][j][k].m_ucScoreRank = 0;
				m_SaveData.m_HighScores[i][j][k].m_ucTimeRank = 0;
				m_SaveData.m_HighScores[i][j][k].padding = 0;
				k++;
			}
		}
	}
	resetHighScores();

	// Reset (some) timers
	m_SaveData.m_dwClutchTimer = 0;
	m_SaveData.m_dwUnusedTimer = 0;
}

// Address: 0x0003B3C0
// Status: matching
void CSaveData::ResetSelectedTags() {
	for (UINT i = 0; i < 2; i++) {
		for (UINT j = 0; j < 4; j++) {
			for (UINT k = 0; k < 5; k++) {
				m_dwSelectedTags[i][j][k] = g_defaultSelectedTags[j][k];
				m_bCustomTagSelected[i][j][k] = FALSE;
			}
		}
	}
}

// Address: 0x0003B420
// Status: matching
void CSaveData::SaveDataResetTutorial() {
	// Copy into scratch
	g_scratchPad.saveData = m_SaveData;

	// Re-initialize active save data
	Reset();

	// Persist Potts unlock state so he (dis)appears correctly in Garage
	m_SaveData.m_dwUnlockedChars = g_scratchPad.saveData.m_dwUnlockedChars & 0x20000;

	// Persist special flags
	sdData * lpSaved = &g_scratchPad.saveData;
	for (UINT i = 0; i < 16; i++) {
		m_SaveData.m_dwSpecialFlags[i] = lpSaved->m_dwSpecialFlags[i];
	}

	// Persist graffiti souls
	for (int i = 0; i < 8; i++) {
		m_SaveData.m_dwSpawnedSouls[i] = g_scratchPad.saveData.m_dwSpawnedSouls[i];
		m_SaveData.m_dwCollectedSouls[i] = g_scratchPad.saveData.m_dwCollectedSouls[i];
		m_SaveData.m_dwHeldSouls[i] = g_scratchPad.saveData.m_dwHeldSouls[i];
	}
	m_SaveData.m_dwPlaytimeFrames = g_scratchPad.saveData.m_dwPlaytimeFrames;

	// Persist settings
	m_SaveData.m_Settings = g_scratchPad.saveData.m_Settings;
}

// Address: 0x0003B5A0
// Status: matching
// The high scores are read through a pointer to the scratch save data; indexing
// g_scratchPad directly makes the compiler address the source relative to `this`.
void CSaveData::SaveDataResetTestRun() {
	// Back up to scratch
	g_scratchPad.saveData = m_SaveData;

	// Reinitialize
	Reset();

	// Restore high scores
	sdData * lpSaved = &g_scratchPad.saveData;
	for (UINT i = 0; i < 16; i++) {
		for (UINT j = 0; j < 4; j++) {
			for (UINT k = 0; k < 5; k++) {
				m_SaveData.m_HighScores[i][j][k] = lpSaved->m_HighScores[i][j][k];
			}
		}
	}
	m_SaveData.m_dwPlaytimeFrames = g_scratchPad.saveData.m_dwPlaytimeFrames;

	// Restore settings
	m_SaveData.m_Settings = g_scratchPad.saveData.m_Settings;
}

// Address: 0x0003B640
// Status: matching
void CSaveData::SaveDataResetUnused() {
	// Back up to scratch
	g_scratchPad.saveData = m_SaveData;

	// Reinitialize save
	Reset();

	// Restore some things from backup
	m_SaveData.m_Settings = g_scratchPad.saveData.m_Settings;
}

// Address: 0x0003B680
// Status: matching
void CSaveData::SaveDataBackup() {
	m_SaveBack = m_SaveData;
}

// Address: 0x0003B6A0
// Status: matching
void CSaveData::SaveDataRestoreTutorial() {
	// Back up to scratch
	g_scratchPad.saveData = m_SaveData;

	// Restore from stashed
	m_SaveData = m_SaveBack;

	// Restore special flags from backup
	sdData * lpSaved = &g_scratchPad.saveData;
	for (UINT i = 0; i < 16; i++) {
		m_SaveData.m_dwSpecialFlags[i] = lpSaved->m_dwSpecialFlags[i];
	}

	// Restore playtime from backup
	m_SaveData.m_dwPlaytimeFrames = g_scratchPad.saveData.m_dwPlaytimeFrames;
}

// Address: 0x0003B6F0
// Status: matching
// The high scores are read through a pointer to the scratch save data; indexing
// g_scratchPad directly makes the compiler address the source relative to `this`.
void CSaveData::SaveDataRestoreTestRun() {
	// Back up to scratch
	g_scratchPad.saveData = m_SaveData;

	// Restore from stashed
	m_SaveData = m_SaveBack;

	// Restore high scores
	sdData * lpSaved = &g_scratchPad.saveData;
	for (UINT i = 0; i < 16; i++) {
		for (UINT j = 0; j < 4; j++) {
			for (UINT k = 0; k < 5; k++) {
				m_SaveData.m_HighScores[i][j][k] = lpSaved->m_HighScores[i][j][k];
			}
		}
	}

	// Restore playtime from backup
	m_SaveData.m_dwPlaytimeFrames = g_scratchPad.saveData.m_dwPlaytimeFrames;
}

// Address: 0x0003B790
// Status: matching
void CSaveData::SaveDataRestoreUnused() {
	// Back up to scratch
	g_scratchPad.saveData = m_SaveData;

	// Restore from stashed
	m_SaveData = m_SaveBack;
}

// The destructor and the constructor of the one object, g_SaveData. Both are
// expanded where the global is made and unmade and leave no copy; the scalar
// deleting destructor follows the first of them, so it sits here, in front of
// AddHighScore.
// Layout: stand-in (the destructor and the constructor defined inline outside the class at this point, for where the scalar deleting destructor is emitted)
inline CSaveData::~CSaveData() {
}

inline CSaveData::CSaveData() {
	Reset();
}

// Address: 0x0018AD60
// Status: matching
// Symbol: _$E1
// Address: 0x0018C9A0
// Status: matching
// Symbol: _$E2
// Address: 0x001EFFB0
CSaveData g_SaveData;

// Address: 0x0003B7C0
// Status: matching
// CSaveData::`scalar deleting destructor', generated with the vtable; the
// empty destructor is inline in it (only the vtable store remains).

// Address: 0x0003B7E0
// Status: matching
// Quality: stand-in (the stage index computed through a two-word key array that only keeps the two arms apart)
// The two arms are complete copies in the original with different registers
// (lpScore in edi and the shift temporary in ebp for times, ebp and ebx for
// points), joined only at the last byte store. With the plain stage index
// expression VC7 merges the whole insertion of both arms (or, with a signed
// shift index in one arm, steps its pointer with add ecx, -8). Computing the
// index through a two-element key array (high word, then key) keeps the arms
// apart; scalar locals, an inline helper and other array layouts do not.
void CSaveData::AddHighScore(DWORD dwStageId, eTESTRUN Type, STestRunScoreUnpacked * lpScore) {
	DWORD key[2];
	key[1] = dwStageId >> 0x10;
	key[0] = (dwStageId & 0xffff) % 10 + (key[1] % 10) * 10;
	DWORD dwStageIndex = g_stageIdToStageIndex[key[0]];

	// Only the score added by this call is flagged as most recent
	memset(m_bMostRecentHighScore, 0, sizeof m_bMostRecentHighScore);

	sdData::sdTestRunScore * lpScores = m_SaveData.m_HighScores[dwStageIndex][Type];

	switch (Type) {
		case eTESTRUN_GRAFFITI:
		case eTESTRUN_DASH:
		case eTESTRUN_FLAG:
			// Times: lower is better
			for (UINT dwRank = 0; dwRank < 5; dwRank++) {
				if (lpScores[dwRank].m_dwScore > lpScore->m_dwScore) {
					// Shift worse scores down
					for (UINT i = 4; i > dwRank; i--) {
						lpScores[i] = lpScores[i - 1];
					}

					memset(&lpScores[dwRank], 0, sizeof lpScores[dwRank]);
					lpScores[dwRank].m_dwScore     = lpScore->m_dwScore;
					lpScores[dwRank].m_ucCharacter = (unsigned char)lpScore->m_Character;
					lpScores[dwRank].m_ucScoreRank = (unsigned char)lpScore->m_dwScoreRank;
					lpScores[dwRank].m_ucTimeRank  = (unsigned char)lpScore->m_dwTimeRank;
					m_bMostRecentHighScore[dwStageIndex][Type][dwRank] = TRUE;
					return;
				}
			}
			break;

		case eTESTRUN_TECH:
			// Points: higher is better
			for (UINT dwRank = 0; dwRank < 5; dwRank++) {
				if (lpScores[dwRank].m_dwScore < lpScore->m_dwScore) {
					// Shift worse scores down
					for (UINT i = 4; i > dwRank; i--) {
						lpScores[i] = lpScores[i - 1];
					}

					memset(&lpScores[dwRank], 0, sizeof lpScores[dwRank]);
					lpScores[dwRank].m_dwScore     = lpScore->m_dwScore;
					lpScores[dwRank].m_ucCharacter = (unsigned char)lpScore->m_Character;
					lpScores[dwRank].m_ucScoreRank = (unsigned char)lpScore->m_dwScoreRank;
					lpScores[dwRank].m_ucTimeRank  = (unsigned char)lpScore->m_dwTimeRank;
					m_bMostRecentHighScore[dwStageIndex][Type][dwRank] = TRUE;
					return;
				}
			}
			break;
	}
}

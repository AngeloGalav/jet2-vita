"""The game's pointers kept in 32-bit integers, declared as the pointers they are, for the files that are Jet2's: each
(old, new) must occur exactly once in the file as build.py's other changes leave it (x64/edits.py,
x64/ptr32_fixes.py). A file of src/ is changed there. tools/widecheck.py counts what is left."""

WIDE = {
    'JSRF/Input/PlayerRumble.cpp': [
        ('// Address: 0x000A1C50\n// Status: matching\nint CPlayer::StartTiredLoop() {\n\treturn playSound((UINT)this->playerSfxFileID, 15, &this->position);\n}', '// Address: 0x000A1C50\n// Status: matching\nint CPlayer::StartTiredLoop() {\n\treturn playSound(this->playerSfxFileID, 15, &this->position);\n}'),
        ('// Address: 0x000A1C70\n// Status: matching\nvoid CPlayer::StartLoopSound() {\n\tif (this->loopSound < 0) {\n\t\tthis->loopSound = playSound((UINT)this->playerSfxFileID, 0x17, &this->position);\n\t}\n}', '// Address: 0x000A1C70\n// Status: matching\nvoid CPlayer::StartLoopSound() {\n\tif (this->loopSound < 0) {\n\t\tthis->loopSound = playSound(this->playerSfxFileID, 0x17, &this->position);\n\t}\n}'),
    ],
    'JSRF/Effect/CLensFlare.hpp': [
        ('\tvoid *             layer1Texture;', '\tUINT               layer1Texture;'),
        ('\tvoid *             layer2Texture;', '\tUINT               layer2Texture;'),
    ],
    'JSRF/Player/CPlayer.hpp': [
        ('\tvoid *    commonSfxFileID;', '\tUINT      commonSfxFileID;'),
        ('\tvoid *    playerSfxFileID;', '\tUINT      playerSfxFileID;'),
    ],
    'JSRF/Mission/CMission.hpp': [
        ('	DWORD * portalsAllocated;', '	struct Portal ** portalsAllocated;'),
        ('	DWORD * planeRegionsAllocated;', '	struct PlaneRegion ** planeRegionsAllocated;'),
        ('	DWORD * boxRegionListsAllocated;', '	struct BoxArea ** boxRegionListsAllocated;'),
        ('	DWORD * exitNameRegionsAllocated;', '	void ** exitNameRegionsAllocated;'),
        ('	DWORD * racePathListsAllocated;', '	struct RacePath ** racePathListsAllocated;'),
        ('	DWORD * cameraRegionsAllocated;', '	struct CameraRegion ** cameraRegionsAllocated;'),
        ('	DWORD * deathWarpsAllocated;', '	struct DeathWarp ** deathWarpsAllocated;'),
        ('	DWORD * teleportersAllocated;', '	struct Teleporter ** teleportersAllocated;'),
        ('	DWORD * challengeRegionListsAllocated;', '	struct ChallengeRegion ** challengeRegionListsAllocated;'),
        ('	float * keyDataEnd_MAYBE[4];', '	UINT    keyDataEnd_MAYBE[4];'),
    ],
    'JSRF/Files/FileManager.hpp': [
        ('\tDWORD eventFiles[300];', '\tvoid * eventFiles[300];'),
        ('\tDWORD effectFileBuf;', '\tvoid * effectFileBuf;'),
    ],
    'JSRF/Files/IconAndSprNormLoaders.hpp': [
        ('\tDWORD          device;  ', '\tCBufferEntryList * device;'),
    ],
    'MUSASHI/MGameGL.hpp': [
        ('extern DWORD          g_device;', 'extern D3DDevice *   g_device;'),
    ],
    'MUSASHI/MGameGL.cpp': [
        ('extern DWORD g_device;', 'extern D3DDevice * g_device;'),
    ],
    'MUSASHI/GraphicsInitialize.cpp': [
        ('DWORD g_device = 0;', 'D3DDevice * g_device = 0;'),
        ('D3DDevice_AddRef(); return g_device;', 'D3DDevice_AddRef(); return (DWORD)g_device;'),
    ],
    # the action manager's globals that hold a pointer: a table of pointers beside the numbers (SetGlobalPointer, GetGlobalPointer)
    'JSRF/Event/Action.hpp': [
        ('	unsigned     m_depthBufferKey1_MAYBE;\n\n	CActMan(unsigned *, unsigned);',
         '	unsigned     m_depthBufferKey1_MAYBE;\n	void *        m_GlobalPointers[GLOBAL_CNT];   // the pointers kept by SetGlobalPointer; last, so that no member moves\n\n	CActMan(unsigned *, unsigned);'),
        ('	DWORD GetGlobal(eGLOBAL Index);\n',
         '	DWORD GetGlobal(eGLOBAL Index);\n	void  SetGlobalPointer(eGLOBAL Index, void * p);\n	void * GetGlobalPointer(eGLOBAL Index);\n'),
    ],
    'JSRF/Stage/CFallingStageObjects.cpp': [
        ('SomePerPlayerObjMember * src = (SomePerPlayerObjMember *)g_lpActMan->GetGlobal((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + i));',
         'SomePerPlayerObjMember * src = (SomePerPlayerObjMember *)g_lpActMan->GetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + i));'),
        ('D3DVECTOR * target = (D3DVECTOR *)g_lpActMan->GetGlobal((eGLOBAL)(eGLOBAL_ENDPOS + i));',
         'D3DVECTOR * target = (D3DVECTOR *)g_lpActMan->GetGlobalPointer((eGLOBAL)(eGLOBAL_ENDPOS + i));'),
        ('SomePerPlayerObjMember * src = (SomePerPlayerObjMember *)g_lpActMan->GetGlobal((eGLOBAL)(eGLOBAL_SETBYMSSNMGR_BASE + k));',
         'SomePerPlayerObjMember * src = (SomePerPlayerObjMember *)g_lpActMan->GetGlobalPointer((eGLOBAL)(eGLOBAL_SETBYMSSNMGR_BASE + k));'),
    ],
    'JSRF/Mission/TalkCharLive.cpp': [
        ('g_lpActMan->SetGlobal((eGLOBAL)(j + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), (DWORD)&this->records[i]);',
         'g_lpActMan->SetGlobalPointer((eGLOBAL)(j + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), &this->records[i]);'),
    ],
}

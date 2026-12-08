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
    'JSRF/Files/MotionFile.cpp': [
        ('\tvoid * block = operator new(size + 0x14);\n\tif (block != NULL) {\n\t\tvoid * aligned = (void *)(((DWORD)block + 0x13) & ~0xF);\n\t\t((void **)aligned)[-1] = block;\n\t\tresult = aligned;',
         '\tvoid * block = operator new(size + 0x10 + sizeof(void *));\n\tif (block != NULL) {\n\t\tvoid * aligned = (void *)(((size_t)block + sizeof(void *) + 0xF) & ~(size_t)0xF);\n\t\tmemcpy((char *)aligned - sizeof(void *), &block, sizeof(void *));\n\t\tresult = aligned;'),
        ('\toperator delete(((void **)block)[-1]);', '\tvoid * original;\n\tmemcpy(&original, (char *)block - sizeof(void *), sizeof(void *));\n\toperator delete(original);'),
    ],
    'JSRF/Musashi.hpp': [
        ('CreateSoundSystem(DWORD window, IUnknown', 'CreateSoundSystem(HWND window, IUnknown'),
    ],
    'MUSASHI/CDrawBuffer.cpp': [
        ('(((DWORD)this + 0x13) & 0xFFFFFFF0)', '(((size_t)this + 0x13) & ~(size_t)0xF)'),
        ('(((DWORD)this->stateStorage + 15) & ~15)', '(((size_t)this->stateStorage + 15) & ~(size_t)15)'),
        ('SetWorldMatrix_MAYBE(DWORD matrix) {\n\tg_drawGraphics->setTransform(7, (D3DMATRIX *)matrix);', 'SetWorldMatrix_MAYBE(D3DMATRIX * matrix) {\n\tg_drawGraphics->setTransform(7, matrix);'),
        ('CBufferEntryList::SetMemory(DWORD vertexData, DWORD indexData) {', 'CBufferEntryList::SetMemory(void * vertexData, DWORD indexData) {'),
    ],
    'MUSASHI/CBufferEntryList.hpp': [
        ('SetWorldMatrix_MAYBE(DWORD matrix);', 'SetWorldMatrix_MAYBE(D3DMATRIX * matrix);'),
        ('SetMemory(DWORD vertexData, DWORD indexData);', 'SetMemory(void * vertexData, DWORD indexData);'),
        ('DWORD vertexMemory;  ', 'void * vertexMemory;'),
    ],
    'MUSASHI/CMGameGL.hpp': [
        ('DWORD vertexMemory;', 'void * vertexMemory;'),
    ],
    'MUSASHI/ShadowVolumes.cpp': [
        ('(((DWORD)g_lightVectorStorage + 15) & ~15)', '(((size_t)g_lightVectorStorage + 15) & ~(size_t)15)'),
    ],
    'MUSASHI/CInputDevice.hpp': [
        ('Initialize(DWORD manager, DWORD window,', 'Initialize(void * manager, DWORD window,'),
        ('DWORD                 manager;', 'void *                manager;'),
    ],
    'MUSASHI/CInputDevice.cpp': [
        ('CInputDevice::Initialize(DWORD manager, DWORD window,', 'CInputDevice::Initialize(void * manager, DWORD window,'),
        ('DWORD mapping = (DWORD)data.held;', 'BYTE * mapping = (BYTE *)data.held;'),
        ('mapped = *(DWORD *)(entry + mapping);\n     value = values[offset];', 'mapped = *(DWORD *)(mapping + entry);\n     value = values[offset];'),
        ('mapped = *(DWORD *)(entry + mapping);\n     value = *(DWORD *)(values + offset);', 'mapped = *(DWORD *)(mapping + entry);\n     value = *(DWORD *)(values + offset);'),
    ],
    'MUSASHI/ControllerCOM_MAYBEInterface.hpp': [
        ('Initialize(DWORD manager, DWORD window, IDirectInputDevice8 * device) = 0;', 'Initialize(void * manager, DWORD window, IDirectInputDevice8 * device) = 0;'),
        ('CreateController(void * entry, DWORD * out) = 0;', 'CreateController(void * entry, CController * * out) = 0;'),
    ],
    'MUSASHI/CInputManager.hpp': [
        ('CreateController(void * entry, DWORD * out);', 'CreateController(void * entry, CController * * out);'),
    ],
    'MUSASHI/CInputManager.cpp': [
        ('object->Initialize((DWORD)con, con->window, lower);', 'object->Initialize(con, con->window, lower);'),
        ('CInputManager::CreateController(void * entry, DWORD * out) {', 'CInputManager::CreateController(void * entry, CController * * out) {'),
        ('*out = (DWORD)object;', '*out = object;'),
        ('this->CreateController(&setup->entries[i],(DWORD *)&this->controllers[i]);', 'this->CreateController(&setup->entries[i], &this->controllers[i]);'),
    ],
    'MUSASHI/CController.hpp': [
        ('DWORD           initialized;', 'IUnknown *      initialized;'),
    ],
    'MUSASHI/Controller.cpp': [
        ('this->initialized = (DWORD)source;', 'this->initialized = source;'),
    ],
    'MUSASHI/SoundSystemFactory.hpp': [
        ('MakeCopy(DWORD a) = 0;', 'MakeCopy(IUnknown * * a) = 0;'),
        ('MakeCopy(SoundObject * item, DWORD out);', 'MakeCopy(SoundObject * item, IUnknown * * out);'),
        ('CreateSoundSystem(DWORD window, IUnknown', 'CreateSoundSystem(HWND window, IUnknown'),
        ('CreateDirectSound(DWORD window);', 'CreateDirectSound(HWND window);'),
        ('DWORD window;                     // 0x10', 'HWND window;                      // 0x10'),
    ],
    'MUSASHI/CSoundManager.hpp': [
        ('CreateDirectSound(DWORD window) = 0;', 'CreateDirectSound(HWND window) = 0;'),
    ],
    'MUSASHI/CStreamSound.hpp': [
        ('MakeCopy(DWORD a) { return E_NOTIMPL; }', 'MakeCopy(IUnknown * * a) { return E_NOTIMPL; }'),
    ],
    'MUSASHI/SoundManager.cpp': [
        ('CSoundManager::MakeCopy(SoundObject * item, DWORD out) {', 'CSoundManager::MakeCopy(SoundObject * item, IUnknown * * out) {'),
    ],
    'MUSASHI/CSoundSystem.cpp': [
        ('CreateSoundSystem(DWORD window, IUnknown', 'CreateSoundSystem(HWND window, IUnknown'),
        ('CSoundSystem::CreateDirectSound(DWORD window) {', 'CSoundSystem::CreateDirectSound(HWND window) {'),
        ('DWORD level = this->window;', 'HWND level = this->window;'),
        ('(HWND)level, 3);', 'level, 3);'),
        ('manager->MakeCopy(item, (DWORD)&copy);', 'manager->MakeCopy(item, &copy);'),
    ],
    'MUSASHI/AsyncFile.hpp': [
        ('MakeNamedEvent(DWORD a, DWORD b, DWORD c, DWORD d, CEventGroup', 'MakeNamedEvent(void * a, DWORD b, DWORD c, const char * d, CEventGroup'),
    ],
    'MUSASHI/CAlertableThread.hpp': [
        ('MakeNamedEvent(DWORD a, DWORD b, DWORD c, DWORD d, void * * out', 'MakeNamedEvent(void * a, DWORD b, DWORD c, const char * d, void * * out'),
    ],
    'MUSASHI/EventEntryPoints.cpp': [
        ('MakeNamedEvent(DWORD a, DWORD b, DWORD c, DWORD d, IUnknown * * out, IUnknown * outer);', 'MakeNamedEvent(void * a, DWORD b, DWORD c, const char * d, IUnknown * * out, IUnknown * outer);'),
        ('MakeNamedEvent(DWORD a, DWORD b, DWORD c, DWORD d, IUnknown * * out, IUnknown * outer) {', 'MakeNamedEvent(void * a, DWORD b, DWORD c, const char * d, IUnknown * * out, IUnknown * outer) {'),
        ('MakeEvent((void *)a, b, c, (const char *)d);', 'MakeEvent(a, b, c, d);'),
    ],
    'MUSASHI/FileStream.hpp': [
        ('SetLength(DWORD a) = 0;', 'SetLength(ULONGLONG * a) = 0;'),
        ('SetLength(DWORD a);', 'SetLength(ULONGLONG * a);'),
    ],
    'MUSASHI/FileStream.cpp': [
        ('CFileStream::SetLength(DWORD a) {', 'CFileStream::SetLength(ULONGLONG * a) {'),
        ('SetLength((ULONGLONG *)a);', 'SetLength(a);'),
    ],
    'MUSASHI/CWave.hpp': [
        ('SetLength(DWORD a) = 0;', 'SetLength(ULONGLONG * a) = 0;'),
        ('SetLength(DWORD a) { if (stream != NULL)', 'SetLength(ULONGLONG * a) { if (stream != NULL)'),
        ('SetLength(DWORD a) { if (reader != NULL)', 'SetLength(ULONGLONG * a) { if (reader != NULL)'),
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
        ('D3DResource_Register(vertexBuffer, (PVOID)desc->vertexMemory);', 'D3DResource_Register(vertexBuffer, desc->vertexMemory);'),
        ('(BYTE *)(((DWORD)mem + 0x1F) & 0xFFFFFFE0);\n\t\t\t\tReadBytes((HANDLE)desc->data, aligned, size);\n\t\t\t\tSwizzleLevel((BYTE *)rect', '(BYTE *)(((size_t)mem + 0x1F) & ~(size_t)0x1F);\n\t\t\t\tReadBytes((HANDLE)desc->data, aligned, size);\n\t\t\t\tSwizzleLevel((BYTE *)rect'),
        ('(BYTE *)(((DWORD)mem + 0x1F) & 0xFFFFFFE0);\n\t\t\tReadBytes((HANDLE)desc->data, aligned, size);\n\t\t\tSwizzleLevel((BYTE *)box', '(BYTE *)(((size_t)mem + 0x1F) & ~(size_t)0x1F);\n\t\t\tReadBytes((HANDLE)desc->data, aligned, size);\n\t\t\tSwizzleLevel((BYTE *)box'),
        ('(BYTE *)(((UINT)mem + 0x1F) & 0xFFFFFFE0);', '(BYTE *)(((size_t)mem + 0x1F) & ~(size_t)0x1F);'),
    ],
    'MUSASHI/GraphicsInitialize.cpp': [
        ('DWORD g_device = 0;', 'D3DDevice * g_device = 0;'),
        ('D3DDevice_AddRef(); return g_device;', 'D3DDevice_AddRef(); return (DWORD)g_device;'),
    ],
}

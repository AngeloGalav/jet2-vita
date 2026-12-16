"""The game's pointers kept in 32-bit integers, declared as the pointers they are, for the files that are Jet2's: each
(old, new) must occur exactly once in the file as build.py's other changes leave it (x64/edits.py,
x64/ptr32_fixes.py). A file of src/ is changed there. tools/widecheck.py counts what is left."""

WIDE = {
    # closing the gap in an array of pointers moved four bytes per slot
    'JSRF/Sound/TrtSoundXbox.cpp': [
        ('(this->wavInfoArrCount - i) * 4 - 4);', '(this->wavInfoArrCount - i - 1) * sizeof(*slot));'),
    ],
    # SetModelColour walked the Progress meshes through a ModelNode laid over them (a hard-coded 4-byte layout)
    'JSRF/Player/PlayerHelpers.hpp': [
        ('\tvoid *    texFile;',
         '\tUINT      texFile;'),
        ('struct ModelMaterial {\n\tBYTE pad_0x00[0x10];\n\tint  texture; // 0x10\n\tBYTE pad_0x14[0x20 - 0x14];\n};\n', 'typedef ProgressMeshPart ModelMaterial;\n'),
        ('struct ModelNode {\n\tBYTE                pad_0x00[0x0C];\n\tModelMaterial * materials;     // 0x0C\n\tUINT                materialCount; // 0x10\n\tBYTE                pad_0x14[0x64 - 0x14];\n\tModelNode *     child;         // 0x64\n\tModelNode *     next;          // 0x68\n};\n', 'typedef ProgressMesh ModelNode;\n'),
    ],
    'MUSASHI/InputEntryPoints.cpp': [
        ('CreateInputWrapperManager(DWORD instance, DWORD version,',
         'CreateInputWrapperManager(void * instance, DWORD version,'),
        # the pads' data format says its own size, 0x18 with a 32-bit rgodf: with a whole pointer the struct is 0x20,
        # and CGamepad::StoreDataFormat refused the 0x18 (E_INVALIDARG), so the pad was never made and no input came
        ('const DIDataFormat g_joystickDataFormat = { 0x18,',
         'const DIDataFormat g_joystickDataFormat = { sizeof(DIDataFormat),'),
    ],
    'MUSASHI/CManagerFactory.hpp': [
        ('CreateInputWrapperManager(DWORD instance, DWORD version,',
         'CreateInputWrapperManager(void * instance, DWORD version,'),
    ],
    'MUSASHI/CInputClassFactory.hpp': [
        ('CreateInputWrapperManager(DWORD instance, DWORD version,',
         'CreateInputWrapperManager(void * instance, DWORD version,'),
    ],
    'MUSASHI/CDirectInput8.hpp': [
        ('MakeControllers(DWORD instance, DWORD version) = 0;',
         'MakeControllers(void * instance, DWORD version) = 0;'),
        ('MakeControllers(DWORD instance, DWORD version);',
         'MakeControllers(void * instance, DWORD version);'),
        ('DWORD instance;                      // 0x10',
         'void * instance;                    // 0x10'),
    ],
    'MUSASHI/CDirectInput8.cpp': [
        ('CDirectInput8::MakeControllers(DWORD instance, DWORD version) {',
         'CDirectInput8::MakeControllers(void * instance, DWORD version) {'),
    ],
    'JSRF/Files/CResourceManager.hpp': [
        ('union OffPtr {\n\tvoid * p;\n\tUINT   o;\n};',
         'struct OffPtr {   // the 64-bit build has no offset to read: the file records are built (WideFiles.hpp)\n\tvoid * p;\n};'),
    ],
    'MUSASHI/CGamepad.cpp': [
        ('this->instance.guidInstance.Data1 = (DWORD)this->manager;',
         '((GamepadId *)&this->instance.guidInstance)->manager = this->manager;'),
        ('CGamepad::OpenWithId(DWORD hinst, DWORD version,',
         'CGamepad::OpenWithId(void * hinst, DWORD version,'),
    ],
    'MUSASHI/CGamepad.hpp': [
        ('struct GamepadId {\n\tvoid * manager;\n\tWORD  index;       // the port plus one\n\tWORD  unused;\n\tDWORD pad_0x08[2];\n};',
         '#include <stddef.h>\nstruct GamepadId {   // laid over a GUID: Data1, Data2 (the index), Data3, Data4 (the manager: the whole address)\n\tDWORD pad_0x00;\n\tWORD  index;       // the port plus one\n\tWORD  unused;\n\tvoid * manager;    // 0x08\n};\nstatic_assert(offsetof(GamepadId, index) == 4 && offsetof(GamepadId, manager) == 8, "GamepadId: the layout of the GUID it is laid over");'),
        ('OpenWithId(DWORD hinst, DWORD version,',
         'OpenWithId(void * hinst, DWORD version,'),
    ],
    'MUSASHI/AsyncFile.cpp': [
        ('hr = (HRESULT)((DWORD)g_failedFileName | 0x80000000);',
         'hr = E_FAIL;   // the name is in g_failedFileName'),
    ],
    'MUSASHI/InputManager.cpp': [
        ('CreateInputManager(DWORD instance, DWORD window, DWORD unused, IInputManager * * out, IUnknown * outer) {',
         'CreateInputManager(void * instance, HWND window, DWORD unused, IInputManager * * out, IUnknown * outer) {'),
    ],
    'MUSASHI/DirectInputWrapper.hpp': [
        ('BYTE pad_0x04[0x24]; int offset;',
         'BYTE pad_0x04[0x28]; int offset;'),
        ('SetCooperativeLevel)(IDirectInputDevice8 * self, DWORD hwnd, DWORD flags);',
         'SetCooperativeLevel)(IDirectInputDevice8 * self, HWND hwnd, DWORD flags);'),
        ('RunControlPanel)(IDirectInputDevice8 * self, DWORD hwnd, DWORD flags);',
         'RunControlPanel)(IDirectInputDevice8 * self, HWND hwnd, DWORD flags);'),
        ('RunControlPanel)(IDirectInput8 * self, DWORD hwnd, DWORD flags);',
         'RunControlPanel)(IDirectInput8 * self, HWND hwnd, DWORD flags);'),
    ],
    'CRI/mfci.c': [
        ('Uint32 mfci_get_adr_size(const char *name, Uint32 *size)\n{\n\tchar *endp;\n\tUint32 addr;\n',
         'size_t mfci_get_adr_size(const char *name, Uint32 *size)\n{\n\tchar *endp;\n\tsize_t addr;\n'),
        ('\taddr = strtoul(name, &endp, 16);\n',
         "\taddr = 0;   // strtoul reads 32 bits: the digits, as many as there are (16 for a 64-bit address), are read here\n\tfor (endp = (char *)name; (*endp >= '0' && *endp <= '9') || ((*endp | 0x20) >= 'a' && (*endp | 0x20) <= 'f'); endp++)\n\t\taddr = addr * 16 + (*endp <= '9' ? *endp - '0' : (*endp | 0x20) - 'a' + 10);\n"),
        ('\tSint32 base;\n\tif (h == 0) {',
         '\tsize_t base;\n\tif (h == 0) {'),
    ],
    'JSRF/Mission/MissionClock.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Menu/CEndingPictures.cpp': [
        ('\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_ENDING, 0, 2, index >> 1));',
         '\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_ENDING, 0, 2, index >> 1));'),
    ],
    'JSRF/Hud/NumberCounter.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/FillBar.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/DigitCounter.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/CTotalCounter.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_MARKFONTORDEFAULT,3,0,0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_MARKFONTORDEFAULT,3,0,0));'),
    ],
    'JSRF/Hud/CTickGauge.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/CSummaryGlyphs_MAYBE.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/CSlotGlyphs_MAYBE.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/CScoreCounter.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/CResultCounters.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_MARKFONTORDEFAULT,3,0,0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_MARKFONTORDEFAULT,3,0,0));'),
    ],
    'JSRF/Hud/CPlayerBadges.cpp': [
        ('\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/CounterWindow.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/CNumberPair.cpp': [
        ('\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\t\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Hud/CCanCounter.cpp': [
        ('\tthis->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));',
         '\tthis->texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));'),
    ],
    'JSRF/Menu/SaveMenu.cpp': [
        ("SaveGame('U', this->m_lpvSaveData, (DWORD)g_saveFileName)",
         "SaveGame('U', this->m_lpvSaveData, (size_t)g_saveFileName)"),
        ("CreateSave('U', data, (DWORD)g_saveFileName)",
         "CreateSave('U', data, (size_t)g_saveFileName)"),
    ],
    'JSRF/Mission/Progress.cpp': [
        ('BOOL CXboxSaveManager::CreateSave(char cDriveLetter, void * lpvFileBuffer, DWORD unused) {',
         'BOOL CXboxSaveManager::CreateSave(char cDriveLetter, void * lpvFileBuffer, size_t unused) {'),
        ('BOOL CXboxSaveManager::SaveGame(char cDriveLetter, void * lpvSaveData, DWORD unused) {',
         'BOOL CXboxSaveManager::SaveGame(char cDriveLetter, void * lpvSaveData, size_t unused) {'),
    ],
    'JSRF/Files/CXboxSaveManager.hpp': [
        ('BOOL CreateSave(char cDriveLetter, void* lpvFileBuffer, DWORD unused);',
         'BOOL CreateSave(char cDriveLetter, void* lpvFileBuffer, size_t unused);'),
        ('BOOL SaveGame(char cDriveLetter, void* lpvSaveData, DWORD unused);',
         'BOOL SaveGame(char cDriveLetter, void* lpvSaveData, size_t unused);'),
    ],
    'JSRF/Menu/PauseWindow.cpp': [
        ('} while ((int)connected < (int)&g_activeControllerInput_MAYBE.connected);',
         '} while (connected < &g_activeControllerInput_MAYBE.connected);'),
    ],
    'JSRF/Menu/CSaveMenu.cpp': [
        ('\t\t\t\t\tg_XboxSaveManager.Nop3Arg(header, (int)&this->headers[header].alwaysZero, name);',
         '\t\t\t\t\tg_XboxSaveManager.Nop3Arg(header, (int)(size_t)&this->headers[header].alwaysZero, name);'),
    ],
    'JSRF/Files/LogoFiles.cpp': [
        ('\t\treturn (void *)this->logoFileBufs[id];',
         '\t\treturn (void *)(size_t)this->logoFileBufs[id];'),
    ],
    'JSRF/Files/FileManagerPlayerGet.cpp': [
        ('\t\treturn (void *)ch->pvFileId;',
         '\t\treturn (void *)(size_t)ch->pvFileId;'),
    ],
    'JSRF/Effect/EffectTables.cpp': [
        ('\tcase 1: return (void *)g_effectFileStates[id].textures[z];',
         '\tcase 1: return (void *)(size_t)g_effectFileStates[id].textures[z];'),
    ],
    'JSRF/Menu/VersusTagDraw.cpp': [
        ('\tif (g_backgroundQuad->BeginBatch() >= 0) {\n\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 3));',
         '\tif (g_backgroundQuad->BeginBatch() >= 0) {\n\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 3));'),
        ('\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 3));',
         '\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 3));'),
        ('\t\t\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 4));',
         '\t\t\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 4));'),
    ],
    'JSRF/Menu/VersusModeSelect.cpp': [
        ('\t\t\t\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 2));',
         '\t\t\t\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 2));'),
        ('\t\t\ttexIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 3));',
         '\t\t\ttexIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 3));'),
        ('\t\t\ttexIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 2));',
         '\t\t\ttexIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 2));'),
        ('\t\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 2));',
         '\t\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 2));'),
        ('\t\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 3));',
         '\t\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 3));'),
    ],
    'JSRF/Menu/Opening.cpp': [
        ('\tthis->creditsTexKey = (int)FileGet(eFILETYPE_LOGO, 0, 0, 0);',
         '\tthis->creditsTexKey = (int)(size_t)FileGet(eFILETYPE_LOGO, 0, 0, 0);'),
        ('\tthis->legalTexKey = (int)FileGet(eFILETYPE_LOGO, 1, 0, 0);',
         '\tthis->legalTexKey = (int)(size_t)FileGet(eFILETYPE_LOGO, 1, 0, 0);'),
    ],
    'JSRF/Menu/CharacterGridMenu.cpp': [
        ('\tif (this->quads[0]->BeginBatch() >= 0) {\n\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 3));',
         '\tif (this->quads[0]->BeginBatch() >= 0) {\n\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 3));'),
        ('\t\tint texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_GARAGE, 1, 1, 3));',
         '\t\tint texIndex = g_textureSlots.getTexIndex((UINT)(size_t)FileGet(eFILETYPE_GARAGE, 1, 1, 3));'),
    ],
    'JSRF/Stage/CSysColiManager.cpp': [
        ('void CSysColiManager::RelocateTree(CollisionTreeNode * node, int offset) {',
         '#if 0   // the old relocation: the 64-bit build builds the tree (WideStage.cpp)\nvoid CSysColiManager::RelocateTree(CollisionTreeNode * node, int offset) {'),
        ('}\n\n// Address: 0x000197E0',
         '}\n#endif\n\n// Address: 0x000197E0'),
    ],
    'JSRF/Actor/HoverMember_MAYBE.hpp': [
        ('struct HoverRecords {\n\tBYTE                 pad_0x00[0x0C];\n',
         'struct HoverRecords {\n\tUINT kind_; int testIndex_; void * region_;   // the first words of the MissionRecord (MissionObjectManager.hpp) this is a view of\n'),
    ],
    'JSRF/Event/PlayerCameraModes.hpp': [
        ('\tint          sections;     // 0x08, arguments of g_routeSectionManager.AddSectionRegion\n',
         '\tstruct SectionSource * sections; // 0x08, arguments of g_routeSectionManager.AddSectionRegion\n'),
    ],
    'JSRF/Stage/CSysTagManager.hpp': [
        ('\tUINT tagData;     // a TagData * for kind 0\n',
         '\tvoid * tagData;   // a TagData * for kind 0\n'),
    ],
    'CRI/lsc_ini.c': [
        ('extern void LSC_CallErrFunc(const char *msg, ...);', 'extern void LSC_CallErrFunc(const char *msg, ...);\nextern void LSC_EntryErrFunc(void (*func)(void *obj, char *msg), void *obj);'),
    ],
    'MUSASHI/CAlertableThread.cpp': [
        ('CAlertableThread::StartThread(void * extra, AlertCallback callback, DWORD param, DWORD flags) {', 'CAlertableThread::StartThread(void * extra, AlertCallback callback, void * param, DWORD flags) {'),
    ],
    'MUSASHI/ThreadEntryPoints.cpp': [
        ('StartAlertableThread(void * extra, AlertCallback callback, DWORD param, DWORD flags, IUnknown * * out, IUnknown * outer) {', 'StartAlertableThread(void * extra, AlertCallback callback, void * param, DWORD flags, IUnknown * * out, IUnknown * outer) {'),
    ],
    'MUSASHI/ThreadFactory.hpp': [
        ('StartAlertableThread(void * extra, AlertCallback callback, DWORD param, DWORD flags, IUnknown * * out, IUnknown * outer);', 'StartAlertableThread(void * extra, AlertCallback callback, void * param, DWORD flags, IUnknown * * out, IUnknown * outer);'),
    ],
    'JSRF/Graffiti/GraffitiMenuPictures.cpp': [
        # (one line each: src/'s copy of this file has Windows' line ends, Jet2's has not)
        ('void CGraffitiMenu::CopyFilePicture(int index) {', '// FileManager::markTexFile, the file whose address getMarkTex returns\nstruct MarkTexView { void * file; };\nvoid CGraffitiMenu::CopyFilePicture(int index) {'),
        ('\tDWORD ** file = (DWORD **)FileGet(eFILETYPE_MARKTEX, 0, 0, 0);', '\tMarkTexView * file = (MarkTexView *)FileGet(eFILETYPE_MARKTEX, 0, 0, 0);'),
        ('(BYTE *)*file + 0x12', '(BYTE *)file->file + 0x12'),
    ],
    'JSRF/Mission/CProgressObject.hpp': [
        ('DWORD                unused_0x08;', 'Progress *            sprite2_MAYBE;'),
    ],
    'JSRF/Menu/CTitleScreen.hpp': [
        ('DWORD                 pad_0x04[5];', 'UINT                  modelCount;\n\tvoid *                binA;\n\tUINT                  binACount;\n\tDWORD *               textures;\n\tUINT                  textureCount;'),
    ],
    'JSRF/Files/CCacheBuilder.cpp': [
        ('(UINT)this->cacheTablePaths[this->cacheTableIndex]', '(size_t)this->cacheTablePaths[this->cacheTableIndex]'),
    ],
    'JSRF/Files/Files.hpp': [
        ('BOOL   FileCheck(enum eFILETYPE fileType, UINT id);', 'BOOL   FileCheck(enum eFILETYPE fileType, size_t id);'),
        ('void   FileFree(enum eFILETYPE fileType, UINT id);', 'void   FileFree(enum eFILETYPE fileType, size_t id);'),
        ('void * FileGet(enum eFILETYPE fileType, UINT id, UINT unknown3, UINT unknown4);', 'void * FileGet(enum eFILETYPE fileType, size_t id, UINT unknown3, UINT unknown4);'),
        ('BOOL   FileQueue(enum eFILETYPE fileType, UINT id);', 'BOOL   FileQueue(enum eFILETYPE fileType, size_t id);'),
    ],
    'JSRF/Actor/CAimingWalker.hpp': [
        ('\tBYTE    pad_0x0C[0x8];',
         '\tMotion * pad_0x0C[2];'),
        ('BYTE                   pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
    ],
    'JSRF/Actor/CBounceMachine.hpp': [
        ('BYTE                   pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
    ],
    'JSRF/Actor/CBouncingWalker.hpp': [
        ('BYTE          pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE          pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Effect/CEffectBody.hpp': [
        ('BYTE                   pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE                   pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Stage/CGlowProp_MAYBE.hpp': [
        ('BYTE                   pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
    ],
    'JSRF/Player/CManikin.hpp': [
        ('BYTE                   pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
    ],
    'JSRF/Mission/CObjectiveTarget.hpp': [
        ('struct ObjectiveGroupRecord {\n\tBYTE                 pad_0x00[0x0C];\n',
         'struct ObjectiveGroupRecord {\n\tUINT kind_; int testIndex_; void * region_;   // the first words of the MissionRecord (MissionObjectManager.hpp) this is a view of\n'),
        ('BYTE          pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
    ],
    'JSRF/Actor/CPathThrower_MAYBE.hpp': [
        ('struct PathRecords {\n\tBYTE             pad_0x00[0x0C];\n',
         'struct PathRecords {\n\tUINT kind_; int testIndex_; void * region_;   // the first words of the MissionRecord (MissionObjectManager.hpp) this is a view of\n'),
        ('BYTE          pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE          pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Stage/CPlacedModel.hpp': [
        ('struct PlacementList {\n\tBYTE                    pad_0x00[0x0C];\n',
         'struct PlacementList {\n\tUINT kind_; int testIndex_; void * region_;   // the first words of the MissionRecord (MissionObjectManager.hpp) this is a view of\n'),
        ('BYTE          pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE          pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Player/RailModel.hpp': [
        ('BYTE           pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
    ],
    'JSRF/Actor/CStopWalker_MAYBE.hpp': [
        ('BYTE                   pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
    ],
    'JSRF/Graffiti/CSprayMember.hpp': [
        ('struct SprayMemberRecords {\n\tBYTE     pad_0x00[0x0C];\n',
         'struct SprayMemberRecords {\n\tUINT kind_; int testIndex_; void * region_;   // the first words of the MissionRecord (MissionObjectManager.hpp) this is a view of\n'),
        ('BYTE           pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE           pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Graffiti/CSprayer.hpp': [
        ('BYTE          pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE          pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Graffiti/CTagTarget.hpp': [
        ('struct TagTargetRecords {\n\tBYTE                 pad_0x00[0x0C];\n',
         'struct TagTargetRecords {\n\tUINT kind_; int testIndex_; void * region_;   // the first words of the MissionRecord (MissionObjectManager.hpp) this is a view of\n'),
        ('BYTE           pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE           pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Actor/CTagWalker_MAYBE.hpp': [
        ('BYTE                   pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE                   pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Actor/CThrowingWalker.hpp': [
        ('BYTE                   pad_0x04[0x14];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('BYTE                   pad_0x1C[4];', 'UINT animationCount;'),
    ],
    'JSRF/Effect/CMotionTrail.hpp': [
        ('\tBYTE   pad_0x00[0x64];',
         '\tvoid * pad_0x00[25];   // the twenty-sixth of the animations'),
        ('BYTE                pad_0x04[0x0C];', 'UINT modelCount; void * modelData; UINT modelDataCount;'),
        ('BYTE                pad_0x14[4];', 'UINT textureCount;'),
    ],
    'JSRF/Event/EventPlayerTypes.hpp': [
        ('BYTE     pad_0x24[0x34 - 0x24];', 'UINT    spanCnt_; void * spanIds_; void * spanStart_; void * spanEnd_;'),
        ('BYTE     pad_0x50[0x54 - 0x50];', 'void *  animationUnused_;'),
        ('BYTE     pad_0x5C[0x60 - 0x5C];', 'void *  sceneIds_;'),
        ('DWORD     unused_0x14;', 'void *    unused_0x14;'),
        ('DWORD    unused_0x118;', 'void *   unused_0x118;'),
        ('BYTE    pad_0x20[0x24 - 0x20];', 'UINT    pathCnt_;'),
        ('BYTE    pad_0x3C[0x44 - 0x3C];', 'UINT    idCnt_; void * ids_;'),
        ('BYTE    pad_0x48[0x60 - 0x48];', 'UINT    extraResourceCnt_; void * names_; void * fetched_; void * unusedA_; void * unusedB_; void * headers_;'),
        ('BYTE    pad_0x84[0x88 - 0x84];', 'void *  kindUnusedA_;'),
        ('BYTE    pad_0x90[0x94 - 0x90];', 'void *  kindUnusedB_;'),
        ('BYTE    pad_0xA4[0xBC - 0xA4];', 'UINT    clothCnt_; void * clothModels_; void * clothGrids_; UINT lookModelCnts_[3];'),
        ('BYTE    pad_0xC8[0xD0 - 0xC8];', 'UINT    sceneAnimCnt_; void * sceneAnimNames_;'),
        ('BYTE    pad_0xD4[0xE8 - 0xD4];', 'UINT    textureCnt_; void * textures_; DWORD unused_0xDC_; void * modelData_; void * binData_;'),
        ('BYTE    pad_0x1A8[4];', 'UINT    effectFileCnt_;'),
        ('BYTE  pad_0x04[0x18 - 0x04];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('struct EventEffectFile {\n\tint file;\n\tint unused_0x04;\n',
         'struct EventEffectFile {\n\tvoid * file;          // the head of an EventEffectList\n\tvoid * unused_0x04;   // its tail\n'),
    ],
    'JSRF/Player/PlayerSnapshot.hpp': [
        ('BYTE        pad_0x04[0x18 - 0x04];', 'UINT modelCount; void * modelData; UINT modelDataCount; void * textureKeys; UINT textureCount;'),
        ('DWORD       unused_0x1C;', 'UINT animationCount;'),
    ],
    "JSRF/Files/FileTypeReaders.cpp": [
        ('memset(&this->titleModels, 0, 10 * sizeof(DWORD));',
         'memset(&this->titleModels, 0, (BYTE *)&this->titleLoaded + sizeof(this->titleLoaded) - (BYTE *)&this->titleModels);'),
        ('memset(&this->ending, 0, 7 * sizeof(DWORD));',
         'memset(&this->ending, 0, (BYTE *)&this->ending.read + sizeof(this->ending.read) - (BYTE *)&this->ending);'),
        ('memset(this->progressObjects, 0, 5 * sizeof(DWORD));',
         'memset(this->progressObjects, 0, (BYTE *)&this->progressRead + sizeof(this->progressRead) - (BYTE *)this->progressObjects);'),
        ('memset(this->markBinHandles_MAYBE, 0, 16 * sizeof(DWORD));',
         'memset(this->markBinHandles_MAYBE, 0, (BYTE *)&this->markRead + sizeof(this->markRead) - (BYTE *)this->markBinHandles_MAYBE);'),
        ('memset(&this->markTexFile, 0, 3 * sizeof(DWORD));',
         'memset(&this->markTexFile, 0, (BYTE *)&this->markTexIndex + sizeof(this->markTexIndex) - (BYTE *)&this->markTexFile);'),
        ('memset(&this->tagFile, 0, 3 * sizeof(DWORD));',
         'memset(&this->tagFile, 0, (BYTE *)&this->multiplayer + sizeof(this->multiplayer) - (BYTE *)&this->tagFile);'),
        ('memset(&this->markDefaultFile, 0, 3 * sizeof(DWORD));',
         'memset(&this->markDefaultFile, 0, (BYTE *)&this->markDefaultIndex + sizeof(this->markDefaultIndex) - (BYTE *)&this->markDefaultFile);'),
        ('memset(&this->file27File, 0, 3 * sizeof(DWORD));',
         'memset(&this->file27File, 0, (BYTE *)&this->file27Index + sizeof(this->file27Index) - (BYTE *)&this->file27File);'),
        ('memset(&this->file28File, 0, 3 * sizeof(DWORD));',
         'memset(&this->file28File, 0, (BYTE *)&this->file28Index + sizeof(this->file28Index) - (BYTE *)&this->file28File);'),
        ('#include "../Event/ActSequence.hpp"\n', '#include "../Event/ActSequence.hpp"\n#include "../Menu/CTitleScreen.hpp"\n#include "../Mission/CProgressObject.hpp"\n#include "../Menu/CUncoveredPauseMenu.hpp"\n#include "../Actor/CAimingWalker.hpp"\n#include "../Actor/CBounceMachine.hpp"\n#include "../Actor/CBouncingWalker.hpp"\n#include "../Effect/CEffectBody.hpp"\n#include "../Effect/CMotionTrail.hpp"\n#include "../Event/EventPlayerTypes.hpp"\n#include "../Stage/CGlowProp_MAYBE.hpp"\n#include "../Player/CManikin.hpp"\n#include "../Mission/CObjectiveTarget.hpp"\n#include "../Actor/CPathThrower_MAYBE.hpp"\n#include "../Player/PlayerSnapshot.hpp"\n#include "../Stage/CPlacedModel.hpp"\n#include "../Player/RailModel.hpp"\n#include "../Actor/CStopWalker_MAYBE.hpp"\n#include "../Graffiti/CSprayMember.hpp"\n#include "../Graffiti/CSprayer.hpp"\n#include "../Graffiti/CTagTarget.hpp"\n#include "../Actor/CTagWalker_MAYBE.hpp"\n#include "../Actor/CThrowingWalker.hpp"\n\n// The structures laid over what FileGet returns mirror the members they stand on, one for one: a run of\n// FileManager\'s members (MIRROR_RUN) or a PeopleRecord (MIRROR_RECORD), whatever the size of a pointer.\n#include <stddef.h>\n#define MIRROR_RUN(View, vm, first, member) static_assert(offsetof(View, vm) == offsetof(FileManager, member) - offsetof(FileManager, first), #View "::" #vm " is not FileManager::" #member)\n#define MIRROR_RECORD(View, vm, rm) static_assert(offsetof(View, vm) == offsetof(PeopleRecord, rm), #View "::" #vm " is not PeopleRecord::" #rm)\n// getTitle kind 0: titleModels to titleBinB\nMIRROR_RUN(TitleFile, sprites, titleModels, titleModels);\nMIRROR_RUN(TitleFile, modelCount, titleModels, titleModelCount);\nMIRROR_RUN(TitleFile, binA, titleModels, titleBinA);\nMIRROR_RUN(TitleFile, binACount, titleModels, titleBinACount);\nMIRROR_RUN(TitleFile, textures, titleModels, titleTextures);\nMIRROR_RUN(TitleFile, textureCount, titleModels, titleTextureCount);\nMIRROR_RUN(TitleFile, animation, titleModels, titleBinB);\n// getProgress: progressObjects[3] and progressTable\nMIRROR_RUN(ProgressFile, sprite0, progressObjects, progressObjects[0]);\nMIRROR_RUN(ProgressFile, sprite1, progressObjects, progressObjects[1]);\nMIRROR_RUN(ProgressFile, sprite2_MAYBE, progressObjects, progressObjects[2]);\nMIRROR_RUN(ProgressFile, frames, progressObjects, progressTable);\n// getTitle kind 1 (playdemo) and getEnding kind 1 (ending, from count): the demo file\nMIRROR_RUN(DemoFile, count, playdemo.count, playdemo.count);\nMIRROR_RUN(DemoFile, missionCode, playdemo.count, playdemo.chapterAndMission);\nMIRROR_RUN(DemoFile, charIds, playdemo.count, playdemo.charId0);\nMIRROR_RUN(DemoFile, entries, playdemo.count, playdemo.entries);\nMIRROR_RUN(DemoFile, count, ending.count, ending.count);\nMIRROR_RUN(DemoFile, missionCode, ending.count, ending.chapterAndMission);\nMIRROR_RUN(DemoFile, charIds, ending.count, ending.charIds);\nMIRROR_RUN(DemoFile, entries, ending.count, ending.entries);\n// getEnemy and getPeople: a record of the table, and the structures the callers read it as\nMIRROR_RECORD(AimingWalkerFile, models, models);\nMIRROR_RECORD(AimingWalkerFile, modelCount, modelCount);\nMIRROR_RECORD(AimingWalkerFile, modelData, modelData);\nMIRROR_RECORD(AimingWalkerFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(AimingWalkerFile, textureKeys, textureKeys);\nMIRROR_RECORD(AimingWalkerFile, textureCount, textureCount);\nMIRROR_RECORD(AimingWalkerFile, animations, animations);\nMIRROR_RECORD(BounceEnemyFile, models, models);\nMIRROR_RECORD(BounceEnemyFile, modelCount, modelCount);\nMIRROR_RECORD(BounceEnemyFile, modelData, modelData);\nMIRROR_RECORD(BounceEnemyFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(BounceEnemyFile, textureKeys, textureKeys);\nMIRROR_RECORD(BounceEnemyFile, textureCount, textureCount);\nMIRROR_RECORD(BounceEnemyFile, animations, animations);\nMIRROR_RECORD(BouncingWalkerFile, models, models);\nMIRROR_RECORD(BouncingWalkerFile, modelCount, modelCount);\nMIRROR_RECORD(BouncingWalkerFile, modelData, modelData);\nMIRROR_RECORD(BouncingWalkerFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(BouncingWalkerFile, textureKeys, textureKeys);\nMIRROR_RECORD(BouncingWalkerFile, textureCount, textureCount);\nMIRROR_RECORD(BouncingWalkerFile, animations, animations);\nMIRROR_RECORD(BouncingWalkerFile, animationCount, animationCount);\nMIRROR_RECORD(BouncingWalkerFile, collisions, extras_MAYBE);\nMIRROR_RECORD(EffectBodyFile, models, models);\nMIRROR_RECORD(EffectBodyFile, modelCount, modelCount);\nMIRROR_RECORD(EffectBodyFile, modelData, modelData);\nMIRROR_RECORD(EffectBodyFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(EffectBodyFile, textureKeys, textureKeys);\nMIRROR_RECORD(EffectBodyFile, textureCount, textureCount);\nMIRROR_RECORD(EffectBodyFile, animations, animations);\nMIRROR_RECORD(EffectBodyFile, animationCount, animationCount);\nMIRROR_RECORD(EffectBodyFile, collisions, extras_MAYBE);\nMIRROR_RECORD(EventEnemyFile, objects, models);\nMIRROR_RECORD(EventEnemyFile, modelCount, modelCount);\nMIRROR_RECORD(EventEnemyFile, modelData, modelData);\nMIRROR_RECORD(EventEnemyFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(EventEnemyFile, textureKeys, textureKeys);\nMIRROR_RECORD(EventEnemyFile, textureCount, textureCount);\nMIRROR_RECORD(EventEnemyFile, list, animations);\nMIRROR_RECORD(GlowPropFile, models, models);\nMIRROR_RECORD(GlowPropFile, modelCount, modelCount);\nMIRROR_RECORD(GlowPropFile, modelData, modelData);\nMIRROR_RECORD(GlowPropFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(GlowPropFile, textureKeys, textureKeys);\nMIRROR_RECORD(GlowPropFile, textureCount, textureCount);\nMIRROR_RECORD(GlowPropFile, animations, animations);\nMIRROR_RECORD(ManikinFile, models, models);\nMIRROR_RECORD(ManikinFile, modelCount, modelCount);\nMIRROR_RECORD(ManikinFile, modelData, modelData);\nMIRROR_RECORD(ManikinFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(ManikinFile, textureKeys, textureKeys);\nMIRROR_RECORD(ManikinFile, textureCount, textureCount);\nMIRROR_RECORD(ManikinFile, animations, animations);\nMIRROR_RECORD(ObjectiveFile, models, models);\nMIRROR_RECORD(ObjectiveFile, modelCount, modelCount);\nMIRROR_RECORD(ObjectiveFile, modelData, modelData);\nMIRROR_RECORD(ObjectiveFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(ObjectiveFile, textureKeys, textureKeys);\nMIRROR_RECORD(ObjectiveFile, textureCount, textureCount);\nMIRROR_RECORD(ObjectiveFile, animations, animations);\nMIRROR_RECORD(PathThrowerFile, models, models);\nMIRROR_RECORD(PathThrowerFile, modelCount, modelCount);\nMIRROR_RECORD(PathThrowerFile, modelData, modelData);\nMIRROR_RECORD(PathThrowerFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(PathThrowerFile, textureKeys, textureKeys);\nMIRROR_RECORD(PathThrowerFile, textureCount, textureCount);\nMIRROR_RECORD(PathThrowerFile, animation, animations);\nMIRROR_RECORD(PathThrowerFile, animationCount, animationCount);\nMIRROR_RECORD(PathThrowerFile, collision, extras_MAYBE);\nMIRROR_RECORD(PeopleFileHeader, objects, models);\nMIRROR_RECORD(PeopleFileHeader, modelCount, modelCount);\nMIRROR_RECORD(PeopleFileHeader, modelData, modelData);\nMIRROR_RECORD(PeopleFileHeader, modelDataCount, modelDataCount);\nMIRROR_RECORD(PeopleFileHeader, textureKeys, textureKeys);\nMIRROR_RECORD(PeopleFileHeader, textureCount, textureCount);\nMIRROR_RECORD(PeopleFileHeader, variantAnimations, animations);\nMIRROR_RECORD(PeopleFileHeader, animationCount, animationCount);\nMIRROR_RECORD(PeopleFileHeader, sharedAnimations, extras_MAYBE);\nMIRROR_RECORD(PlacedModelFile, models, models);\nMIRROR_RECORD(PlacedModelFile, modelCount, modelCount);\nMIRROR_RECORD(PlacedModelFile, modelData, modelData);\nMIRROR_RECORD(PlacedModelFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(PlacedModelFile, textureKeys, textureKeys);\nMIRROR_RECORD(PlacedModelFile, textureCount, textureCount);\nMIRROR_RECORD(PlacedModelFile, animations, animations);\nMIRROR_RECORD(PlacedModelFile, animationCount, animationCount);\nMIRROR_RECORD(PlacedModelFile, collisions, extras_MAYBE);\nMIRROR_RECORD(RailSliderFile, models, models);\nMIRROR_RECORD(RailSliderFile, modelCount, modelCount);\nMIRROR_RECORD(RailSliderFile, modelData, modelData);\nMIRROR_RECORD(RailSliderFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(RailSliderFile, textureKeys, textureKeys);\nMIRROR_RECORD(RailSliderFile, textureCount, textureCount);\nMIRROR_RECORD(RailSliderFile, animation, animations);\nMIRROR_RECORD(RouteFile, models, models);\nMIRROR_RECORD(RouteFile, modelCount, modelCount);\nMIRROR_RECORD(RouteFile, modelData, modelData);\nMIRROR_RECORD(RouteFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(RouteFile, textureKeys, textureKeys);\nMIRROR_RECORD(RouteFile, textureCount, textureCount);\nMIRROR_RECORD(RouteFile, animations, animations);\nMIRROR_RECORD(SprayMemberFile, models, models);\nMIRROR_RECORD(SprayMemberFile, modelCount, modelCount);\nMIRROR_RECORD(SprayMemberFile, modelData, modelData);\nMIRROR_RECORD(SprayMemberFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(SprayMemberFile, textureKeys, textureKeys);\nMIRROR_RECORD(SprayMemberFile, textureCount, textureCount);\nMIRROR_RECORD(SprayMemberFile, animation, animations);\nMIRROR_RECORD(SprayMemberFile, animationCount, animationCount);\nMIRROR_RECORD(SprayMemberFile, collisions, extras_MAYBE);\nMIRROR_RECORD(SprayerFile, models, models);\nMIRROR_RECORD(SprayerFile, modelCount, modelCount);\nMIRROR_RECORD(SprayerFile, modelData, modelData);\nMIRROR_RECORD(SprayerFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(SprayerFile, textureKeys, textureKeys);\nMIRROR_RECORD(SprayerFile, textureCount, textureCount);\nMIRROR_RECORD(SprayerFile, animations, animations);\nMIRROR_RECORD(SprayerFile, animationCount, animationCount);\nMIRROR_RECORD(SprayerFile, collisions, extras_MAYBE);\nMIRROR_RECORD(TagTargetFile, models, models);\nMIRROR_RECORD(TagTargetFile, modelCount, modelCount);\nMIRROR_RECORD(TagTargetFile, modelData, modelData);\nMIRROR_RECORD(TagTargetFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(TagTargetFile, textureKeys, textureKeys);\nMIRROR_RECORD(TagTargetFile, textureCount, textureCount);\nMIRROR_RECORD(TagTargetFile, animation, animations);\nMIRROR_RECORD(TagTargetFile, animationCount, animationCount);\nMIRROR_RECORD(TagTargetFile, collisions, extras_MAYBE);\nMIRROR_RECORD(TagWalkerFile, models, models);\nMIRROR_RECORD(TagWalkerFile, modelCount, modelCount);\nMIRROR_RECORD(TagWalkerFile, modelData, modelData);\nMIRROR_RECORD(TagWalkerFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(TagWalkerFile, textureKeys, textureKeys);\nMIRROR_RECORD(TagWalkerFile, textureCount, textureCount);\nMIRROR_RECORD(TagWalkerFile, animations, animations);\nMIRROR_RECORD(TagWalkerFile, animationCount, animationCount);\nMIRROR_RECORD(TagWalkerFile, collisions, extras_MAYBE);\nMIRROR_RECORD(ThrowingWalkerFile, models, models);\nMIRROR_RECORD(ThrowingWalkerFile, modelCount, modelCount);\nMIRROR_RECORD(ThrowingWalkerFile, modelData, modelData);\nMIRROR_RECORD(ThrowingWalkerFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(ThrowingWalkerFile, textureKeys, textureKeys);\nMIRROR_RECORD(ThrowingWalkerFile, textureCount, textureCount);\nMIRROR_RECORD(ThrowingWalkerFile, animations, animations);\nMIRROR_RECORD(ThrowingWalkerFile, animationCount, animationCount);\nMIRROR_RECORD(ThrowingWalkerFile, collisions, extras_MAYBE);\nMIRROR_RECORD(EnemyFile, models, models);\nMIRROR_RECORD(EnemyFile, modelCount, modelCount);\nMIRROR_RECORD(EnemyFile, modelData, modelData);\nMIRROR_RECORD(EnemyFile, modelDataCount, modelDataCount);\nMIRROR_RECORD(EnemyFile, data, textureKeys);\nMIRROR_RECORD(EnemyFile, textureCount, textureCount);\nMIRROR_RECORD(EnemyFile, animation, animations);\nMIRROR_RECORD(EventPartFile, list, models);\nMIRROR_RECORD(EventPartFile, count, modelCount);\n'),
        ('BOOL FileQueue(eFILETYPE fileType, UINT id) {', 'BOOL FileQueue(eFILETYPE fileType, size_t id) {'),
        ('BOOL FileCheck(eFILETYPE fileType, UINT id) {', 'BOOL FileCheck(eFILETYPE fileType, size_t id) {'),
        ('void * FileGet(eFILETYPE fileType, UINT id, UINT unknown3, UINT unknown4) {', 'void * FileGet(eFILETYPE fileType, size_t id, UINT unknown3, UINT unknown4) {'),
        ('void FileFree(eFILETYPE fileType, UINT id) {', 'void FileFree(eFILETYPE fileType, size_t id) {'),
        ('BOOL FileManager::QueueFile(eFILETYPE FileType, UINT dwFileId) {', 'BOOL FileManager::QueueFile(eFILETYPE FileType, size_t dwFileId) {'),
        ('UINT id = this->currentFileId;', 'size_t id = this->currentFileId;'),
        ('void RelocateSection(FileSection * file) {',
         '#if 0   // the old relocation: no reader of the 64-bit build adds an address to a section\nvoid RelocateSection(FileSection * file) {'),
        ('}\n\n// Address: 0x00025310',
         '}\n#endif\n\n// Address: 0x00025310'),
    ],
    # pointer-table sizes follow the element type
    "JSRF/Effect/EffectView.cpp": [
        ('EffectRecord * record = (EffectRecord *)operator new(0x66C);', 'EffectRecord * record = (EffectRecord *)operator new(sizeof(EffectRecord));'),
        ('memset(record, 0, 0x66C);', 'memset(record, 0, sizeof(EffectRecord));'),
        ('this->stageObjPending->bin1 = (void * __ptr32 *)operator new(section->count << 2);',
         'this->stageObjPending->bin1 = (void * __ptr32 *)operator new(section->count * sizeof(*this->stageObjPending->bin1));'),
        ('this->stageObjPending->bin2 = (void * __ptr32 *)operator new(section->count << 2);',
         'this->stageObjPending->bin2 = (void * __ptr32 *)operator new(section->count * sizeof(*this->stageObjPending->bin2));'),
        ('this->stageObjPending->bin3 = (void * __ptr32 *)operator new(section->count << 2);',
         'this->stageObjPending->bin3 = (void * __ptr32 *)operator new(section->count * sizeof(*this->stageObjPending->bin3));'),
        ('this->stageObjPending->bin4 = (void * __ptr32 *)operator new(section->count << 2);',
         'this->stageObjPending->bin4 = (void * __ptr32 *)operator new(section->count * sizeof(*this->stageObjPending->bin4));'),
        ('this->stageObjPending->bin5 = (void * __ptr32 *)operator new(section->count << 2);',
         'this->stageObjPending->bin5 = (void * __ptr32 *)operator new(section->count * sizeof(*this->stageObjPending->bin5));'),
        ('this->stageObjPending->bin6 = (void * __ptr32 *)operator new(section->count << 2);',
         'this->stageObjPending->bin6 = (void * __ptr32 *)operator new(section->count * sizeof(*this->stageObjPending->bin6));'),
        ('this->stageObjPending->models = (Progress * __ptr32 *)operator new(section->count << 2);',
         'this->stageObjPending->models = (Progress * __ptr32 *)operator new(section->count * sizeof(*this->stageObjPending->models));'),
        ('\tcase 2:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->stageObjFileBuf);\n'
         '\t\t\tthis->stageObjEntry = (FileSectionEntry *)((BYTE *)this->stageObjFileBuf + 0x10);\n'
         '\t\t\tthis->stageObjState = 4;',
         '\tcase 2:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\tthis->stageObjEntry = (FileSectionEntry *)((BYTE *)this->stageObjFileBuf + 0x10);\n'
          '\t\t\tthis->stageObjState = 4;'),
        ('\tcase 5:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tentry = &this->stageObjSection->first;',
         '\tcase 5:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tentry = &this->stageObjSection->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tthis->stageObjPending->bin1[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tthis->stageObjPending->bin1[i] = (void *)SectionData(this->stageObjSection, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\tthis->stageObjPending->bin1Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\tthis->stageObjPending->bin1Count++;\n'
          '\t\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 8:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tentry = &this->stageObjSection->first;',
         '\tcase 8:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tentry = &this->stageObjSection->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tthis->stageObjPending->bin2[i] = (void *)entry->offset;\n'
         '\t\t\t\t\tRelocateEntries(this->stageObjPending->bin2[i]);',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tthis->stageObjPending->bin2[i] = (void *)SectionData(this->stageObjSection, entry);\n'
          '\t\t\t\t\tRelocateEntries(this->stageObjPending->bin2[i]);'),
        ('\t\t\t\tthis->stageObjPending->bin2Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\tthis->stageObjPending->bin2Count++;\n'
          '\t\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0xB:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tentry = &this->stageObjSection->first;',
         '\tcase 0xB:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tentry = &this->stageObjSection->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tthis->stageObjPending->bin3[i] = (void *)entry->offset;\n'
         '\t\t\t\t\tg_collisionManager.RelocateTree((CollisionTreeNode *)this->stageObjPending->bin3[i], (int)this->stageObjPending->bin3[i]);',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tthis->stageObjPending->bin3[i] = (void *)SectionData(this->stageObjSection, entry);\n'
          '\t\t\t\t\tg_collisionManager.RelocateTree((CollisionTreeNode *)this->stageObjPending->bin3[i], (int)this->stageObjPending->bin3[i]);'),
        ('\t\t\t\tthis->stageObjPending->bin3Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\tthis->stageObjPending->bin3Count++;\n'
          '\t\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0xE:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tentry = &this->stageObjSection->first;',
         '\tcase 0xE:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tentry = &this->stageObjSection->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tthis->stageObjPending->bin4[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tthis->stageObjPending->bin4[i] = (void *)SectionData(this->stageObjSection, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\tthis->stageObjPending->bin4Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\tthis->stageObjPending->bin4Count++;\n'
          '\t\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x11:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tthis->stageObjCurrentSection = this->stageObjSection;',
         '\tcase 0x11:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjCurrentSection = this->stageObjSection;'),
        ('\t\t\t\t\tcase 2:\n'
         '\t\t\t\t\t\tif (i <= 4) g_collisionManager.AddIfNonZero((int *)entry->offset, entry->offset);\n'
         '\t\t\t\t\t\tbreak;\n'
         '\t\t\t\t\tcase 3:\n'
         '\t\t\t\t\t\tif (i >= 7 && i <= 0x12) g_collisionManager.AddIfNonZero((int *)entry->offset, entry->offset);\n'
         '\t\t\t\t\t}\n'
         '\t\t\t\t\tthis->stageObjPending->bin5[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\t\tcase 2:\n'
          '\t\t\t\t\t\tif (i <= 4) g_collisionManager.AddIfNonZero((int *)SectionData(this->stageObjSection, entry), (int)(size_t)SectionData(this->stageObjSection, entry));\n'
          '\t\t\t\t\t\tbreak;\n'
          '\t\t\t\t\tcase 3:\n'
          '\t\t\t\t\t\tif (i >= 7 && i <= 0x12) g_collisionManager.AddIfNonZero((int *)SectionData(this->stageObjSection, entry), (int)(size_t)SectionData(this->stageObjSection, entry));\n'
          '\t\t\t\t\t}\n'
          '\t\t\t\t\tthis->stageObjPending->bin5[i] = (void *)SectionData(this->stageObjSection, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\tthis->stageObjPending->bin5Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\tthis->stageObjPending->bin5Count++;\n'
          '\t\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x14:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tentry = &this->stageObjSection->first;',
         '\tcase 0x14:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tentry = &this->stageObjSection->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tthis->stageObjPending->bin6[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tthis->stageObjPending->bin6[i] = (void *)SectionData(this->stageObjSection, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\tthis->stageObjPending->bin6Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\tthis->stageObjPending->bin6Count++;\n'
          '\t\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x17:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->stageObjFileBuf);\n'
         '\t\t\tthis->stageObjEntry = (FileSectionEntry *)((BYTE *)this->stageObjFileBuf + 0x10);\n'
         '\t\t\tthis->stageObjState = 0x19;',
         '\tcase 0x17:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\tthis->stageObjEntry = (FileSectionEntry *)((BYTE *)this->stageObjFileBuf + 0x10);\n'
          '\t\t\tthis->stageObjState = 0x19;'),
        ('\tcase 0x1A:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tentry = &this->stageObjSection->first;',
         '\tcase 0x1A:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tentry = &this->stageObjSection->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tthis->stageObjPending->textures1[i] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tthis->stageObjPending->textures1[i] = g_textureSlots.ParseTexture((void *)SectionData(this->stageObjSection, entry));\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\tthis->stageObjPending->textures1Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\tthis->stageObjPending->textures1Count++;\n'
          '\t\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x1D:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tentry = &this->stageObjSection->first;',
         '\tcase 0x1D:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tentry = &this->stageObjSection->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tthis->stageObjPending->textures2[i] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tthis->stageObjPending->textures2[i] = g_textureSlots.ParseTexture((void *)SectionData(this->stageObjSection, entry));\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\tthis->stageObjPending->textures2Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\tthis->stageObjPending->textures2Count++;\n'
          '\t\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x20:\n'
         '\t\tthis->stageObjSection = (FileSection *)this->stageObjEntry->offset;\n'
         '\t\tthis->stageObjEntry = (FileSectionEntry *)this->stageObjEntry->next;\n'
         '\t\tRelocateSection(this->stageObjSection);\n'
         '\t\tsection = this->stageObjSection;',
         '\tcase 0x20:\n'
          '\t\tthis->stageObjSection = (FileSection *)SectionData((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tthis->stageObjEntry = SectionNext((FileSection *)this->stageObjFileBuf, this->stageObjEntry);\n'
          '\t\tsection = this->stageObjSection;'),
        ('\t\t\tif (sized->size != 0) {\n'
         '\t\t\t\ttotal += ((FileSection *)sized->offset)->count;\n'
         '\t\t\t}\n'
         '\t\t\tsized = (FileSectionEntry *)sized->next;\n'
         '\t\t}',
         '\t\t\tif (sized->size != 0) {\n'
          '\t\t\t\ttotal += ((FileSection *)SectionData(this->stageObjSection, sized))->count;\n'
          '\t\t\t}\n'
          '\t\t\tsized = SectionNext(this->stageObjSection, sized);\n'
          '\t\t}'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tvoid * nodes = (void *)(entry->offset + 0x10);\n'
         '\t\t\t\tRelocateModels((void *)entry->offset, nodes);\n'
         '\t\t\t\tthis->stageObjPending->models[i] = new Progress;',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tvoid * nodes = (void *)((BYTE *)SectionData(this->stageObjSection, entry) + 0x10);\n'
          '\t\t\t\tRelocateModels((void *)SectionData(this->stageObjSection, entry), nodes);\n'
          '\t\t\t\tthis->stageObjPending->models[i] = new Progress;'),
        ('\t\t\tthis->stageObjPending->modelCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->stageObjPending->modelCount++;\n'
          '\t\t\tentry = SectionNext(this->stageObjSection, entry);\n'
          '\t\t}'),
        ('#include "EffectView.hpp"', '#include "EffectView.hpp"\n#include "../Files/WideStage.hpp"'),
        ('g_collisionManager.RelocateTree((CollisionTreeNode *)this->stageObjPending->bin3[i], (int)this->stageObjPending->bin3[i]);',
         'this->stageObjPending->bin3[i] = (void *)LoadCollisionTree(this->stageObjPending->bin3[i], entry->size);'),
        ('\t\t\t\t\tswitch (this->stageObjPending->kind) {\n'
         '\t\t\t\t\tcase 2:\n'
         '\t\t\t\t\t\tif (i <= 4) g_collisionManager.AddIfNonZero((int *)SectionData(this->stageObjSection, entry), (int)(size_t)SectionData(this->stageObjSection, entry));\n'
         '\t\t\t\t\t\tbreak;\n'
         '\t\t\t\t\tcase 3:\n'
         '\t\t\t\t\t\tif (i >= 7 && i <= 0x12) g_collisionManager.AddIfNonZero((int *)SectionData(this->stageObjSection, entry), (int)(size_t)SectionData(this->stageObjSection, entry));\n'
         '\t\t\t\t\t}\n'
         '\t\t\t\t\tthis->stageObjPending->bin5[i] = (void *)SectionData(this->stageObjSection, entry);',
         '\t\t\t\t\tthis->stageObjPending->bin5[i] = (void *)SectionData(this->stageObjSection, entry);\n'
         '\t\t\t\t\tif (GrindPathEntryIsBuilt(this->stageObjPending->kind, i)) this->stageObjPending->bin5[i] = (void *)LoadGrindPathRecord(this->stageObjPending->bin5[i], entry->size);'),
        ('if (this->stageObjPending->bin5 != NULL) { operator delete(this->stageObjPending->bin5);',
         'FreeGrindPathRecords(this->stageObjPending->bin5, this->stageObjPending->bin5Count, this->stageObjPending->kind); if (this->stageObjPending->bin5 != NULL) { operator delete(this->stageObjPending->bin5);'),
        ('if (this->stageObjPending->bin3 != NULL) { operator delete(this->stageObjPending->bin3);',
         'FreeLoadedRecords(this->stageObjPending->bin3, this->stageObjPending->bin3Count); if (this->stageObjPending->bin3 != NULL) { operator delete(this->stageObjPending->bin3);'),
        ('if (file->bin5 != NULL) { operator delete(file->bin5);',
         'FreeGrindPathRecords(file->bin5, file->bin5Count, file->kind); if (file->bin5 != NULL) { operator delete(file->bin5);'),
        ('if (file->bin3 != NULL) { operator delete(file->bin3);',
         'FreeLoadedRecords(file->bin3, file->bin3Count); if (file->bin3 != NULL) { operator delete(file->bin3);'),
        ('RelocateEntries((BYTE *)entry);\n\t\tfor (EffectRecord * p = records; p != NULL; p = p->next) if (p->modelIndex == i) p->sprites = (BYTE *)entry;',
         'BYTE * sprites = (BYTE *)WideLoadMotion((const MotionDisc *)entry);\n\t\tfor (EffectRecord * p = records; p != NULL; p = p->next) if (p->modelIndex == i) p->sprites = sprites;'),
        ('this->stageObjPending->bin2[i] = (void *)SectionData(this->stageObjSection, entry);\n\t\t\t\t\tRelocateEntries(this->stageObjPending->bin2[i]);',
         'this->stageObjPending->bin2[i] = (void *)WideLoadMotion((const MotionDisc *)SectionData(this->stageObjSection, entry));'),
        ('\t\t\t\tRelocateModels((void *)SectionData(this->stageObjSection, entry), nodes);\n'
         '\t\t\t\tthis->stageObjPending->models[i] = new Progress;',
         '\t\t\t\tModelNodes built((void *)SectionData(this->stageObjSection, entry), nodes);\n'
         '\t\t\t\tnodes = (void *)built.nodes;\n'
         '\t\t\t\tthis->stageObjPending->models[i] = new Progress;'),
        ('\t\tcase 0: return (void *)file->textures1[z];',
         '\t\tcase 0: return (void *)(size_t)file->textures1[z];'),
        ('\t\tcase 1: return (void *)file->textures2[z];',
         '\t\tcase 1: return (void *)(size_t)file->textures2[z];'),
    ],
    "JSRF/Files/CacheCarEndingFiles.cpp": [
        ('BOOL FileManager::readCacheTable() {\n\tchar pathBuf[260];\n',
         '#include "WideFiles.hpp"   // CacheTableDisc\n'
         '// The cache tables as the game uses them, built from the file\'s block (which stays loaded: the paths point into it).\n'
         'static SCacheTable g_cacheTable;\nstatic SCacheTable g_dmCacheTable;\n'
         'static void FreeCacheTable(SCacheTable * table) {\n\tif (table->paths != NULL) {\n\t\toperator delete(table->paths);\n\t}\n\ttable->paths = NULL;\n\ttable->count = 0;\n}\n'
         'static void BuildCacheTable(SCacheTable * table, void * block) {\n'
         '\tconst CacheTableDisc * disc = (const CacheTableDisc *)block;\n'
         '\tconst UINT * offsets = (const UINT *)((BYTE *)block + disc->paths);\n'
         '\tFreeCacheTable(table);\n'
         '\ttable->count = disc->count;\n'
         '\ttable->paths = (decltype(table->paths))operator new(disc->count * sizeof(*table->paths));\n'
         '\tfor (UINT i = 0; i < disc->count; i++) {\n\t\ttable->paths[i] = (char *)block + offsets[i];\n\t}\n}\n'
         'BOOL FileManager::readCacheTable() {\n\tchar pathBuf[260];\n'),
        ('\t\tSCacheTable * fbuf = this->cacheTableFileBuf;\n\t\tfbuf->paths = (char * __ptr32 *)((int)fbuf->paths + (int)fbuf);\n\t\tfor (UINT i = 0; i < this->cacheTableFileBuf->count; i++) {\n\t\t\tUINT * path = (UINT *)&this->cacheTableFileBuf->paths[i];\n\t\t\t*path = *path + (UINT)fbuf;\n\t\t}\n',
         '\t\tBuildCacheTable(&g_cacheTable, this->cacheTableFileBuf);\n'),
        ('\t\tSCacheTable * fbuf = this->dmCacheTableBuffer;\n\t\tfbuf->paths = (char * __ptr32 *)((int)fbuf->paths + (int)fbuf);\n\t\tfor (UINT i = 0; i < this->dmCacheTableBuffer->count; i++) {\n\t\t\tUINT * path = (UINT *)&this->dmCacheTableBuffer->paths[i];\n\t\t\t*path = *path + (UINT)fbuf;\n\t\t}\n',
         '\t\tBuildCacheTable(&g_dmCacheTable, this->dmCacheTableBuffer);\n'),
        ('\t\treturn this->cacheTableFileBuf;\n', '\t\treturn this->cacheTableFileBuf != NULL ? &g_cacheTable : NULL;\n'),
        ('\t\treturn this->dmCacheTableBuffer;\n', '\t\treturn this->dmCacheTableBuffer != NULL ? &g_dmCacheTable : NULL;\n'),
        ('BOOL FileManager::initCache(int counter) {\n', 'BOOL FileManager::initCache(int counter) {\n\tFreeCacheTable(&g_cacheTable);\n'),
        ('void FileManager::freeCacheTable(UINT id) {\n', 'void FileManager::freeCacheTable(UINT id) {\n\tFreeCacheTable(&g_cacheTable);\n'),
        ('BOOL FileManager::initDmCacheTable(int counter) {\n', 'BOOL FileManager::initDmCacheTable(int counter) {\n\tFreeCacheTable(&g_dmCacheTable);\n'),
        ('void FileManager::freeDmCacheTable_MAYBE(int id) {\n', 'void FileManager::freeDmCacheTable_MAYBE(int id) {\n\tFreeCacheTable(&g_dmCacheTable);\n'),
        ('reader.cur->bin1 = (void * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->bin1 = (void * __ptr32 *)operator new(section->count * sizeof(*reader.cur->bin1));'),
        ('reader.cur->bin2 = (void * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->bin2 = (void * __ptr32 *)operator new(section->count * sizeof(*reader.cur->bin2));'),
        ('reader.cur->bin3 = (void * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->bin3 = (void * __ptr32 *)operator new(section->count * sizeof(*reader.cur->bin3));'),
        ('reader.cur->colliders = (CollisionTreeNode * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->colliders = (CollisionTreeNode * __ptr32 *)operator new(section->count * sizeof(*reader.cur->colliders));'),
        ('reader.cur->tags = (TagData * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->tags = (TagData * __ptr32 *)operator new(section->count * sizeof(*reader.cur->tags));'),
        ('reader.cur->bin7 = (void * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->bin7 = (void * __ptr32 *)operator new(section->count * sizeof(*reader.cur->bin7));'),
        ('reader.cur->bin8 = (void * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->bin8 = (void * __ptr32 *)operator new(section->count * sizeof(*reader.cur->bin8));'),
        ('reader.cur->models1 = (Progress * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->models1 = (Progress * __ptr32 *)operator new(section->count * sizeof(*reader.cur->models1));'),
        ('reader.cur->models2 = (Progress * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->models2 = (Progress * __ptr32 *)operator new(section->count * sizeof(*reader.cur->models2));'),
        ('\tbinHeld:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)reader.file);\n'
         '\t\t\treader.entry = &((FileSection *)reader.file)->first;\n'
         '\t\t\treader.state = 4;',
         '\tbinHeld:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\treader.entry = &((FileSection *)reader.file)->first;\n'
          '\t\t\treader.state = 4;'),
        ('\tcase 5:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 5:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->bin1[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->bin1[i] = (void *)SectionData(reader.section, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->bin1Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->bin1Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 8:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 8:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->bin2[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->bin2[i] = (void *)SectionData(reader.section, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->bin2Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->bin2Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0xB:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 0xB:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->bin3[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->bin3[i] = (void *)SectionData(reader.section, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->bin3Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->bin3Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x11:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tsection = reader.section;',
         '\tcase 0x11:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tsection = reader.section;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->colliders[i] = (CollisionTreeNode *)entry->offset;\n'
         '\t\t\t\t\tg_collisionManager.RelocateTree(reader.cur->colliders[i], (int)reader.cur->colliders[i]);',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->colliders[i] = (CollisionTreeNode *)SectionData(reader.section, entry);\n'
          '\t\t\t\t\tg_collisionManager.RelocateTree(reader.cur->colliders[i], (int)reader.cur->colliders[i]);'),
        ('\t\t\t\treader.cur->colliderCount++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->colliderCount++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x14:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 0x14:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->tags[i] = (TagData *)entry->offset;\n'
         '\t\t\t\t\tRelocateTagRecord(reader.cur->tags[i]);',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->tags[i] = (TagData *)SectionData(reader.section, entry);\n'
          '\t\t\t\t\tRelocateTagRecord(reader.cur->tags[i]);'),
        ('\t\t\t\treader.cur->tagCount++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->tagCount++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x17:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 0x17:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->bin7[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->bin7[i] = (void *)SectionData(reader.section, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->bin7Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->bin7Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x1A:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 0x1A:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->bin8[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->bin8[i] = (void *)SectionData(reader.section, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->bin8Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->bin8Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tdatHeld:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)reader.file);\n'
         '\t\t\treader.entry = &((FileSection *)reader.file)->first;\n'
         '\t\t\treader.state = 0x1F;',
         '\tdatHeld:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\treader.entry = &((FileSection *)reader.file)->first;\n'
          '\t\t\treader.state = 0x1F;'),
        ('\tcase 0x20:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tsection = reader.section;',
         '\tcase 0x20:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tsection = reader.section;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->textures1[i] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->textures1[i] = g_textureSlots.ParseTexture((void *)SectionData(reader.section, entry));\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->textures1Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->textures1Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x23:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tsection = reader.section;',
         '\tcase 0x23:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tsection = reader.section;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->textures2[i] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->textures2[i] = g_textureSlots.ParseTexture((void *)SectionData(reader.section, entry));\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->textures2Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->textures2Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x26:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tsection = reader.section;',
         '\tcase 0x26:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tsection = reader.section;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tdata = (BYTE *)entry->offset + 0x10;\n'
         '\t\t\t\t\tRelocateModels((void *)entry->offset, data);\n'
         '\t\t\t\t\treader.cur->models1[i] = new Progress;',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tdata = (BYTE *)SectionData(reader.section, entry) + 0x10;\n'
          '\t\t\t\t\tRelocateModels((void *)SectionData(reader.section, entry), data);\n'
          '\t\t\t\t\treader.cur->models1[i] = new Progress;'),
        ('\t\t\t\treader.cur->models1Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->models1Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x29:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tsection = reader.section;',
         '\tcase 0x29:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tsection = reader.section;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tdata = (BYTE *)entry->offset + 0x10;\n'
         '\t\t\t\t\tRelocateModels((void *)entry->offset, data);\n'
         '\t\t\t\t\treader.cur->models2[i] = new Progress;',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tdata = (BYTE *)SectionData(reader.section, entry) + 0x10;\n'
          '\t\t\t\t\tRelocateModels((void *)SectionData(reader.section, entry), data);\n'
          '\t\t\t\t\treader.cur->models2[i] = new Progress;'),
        ('\t\t\t\treader.cur->models2Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->models2Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('BOOL FileManager::checkCacheTableEntry(char * id) {', 'BOOL FileManager::checkCacheTableEntry(size_t id) {'),
        ('void * FileManager::getCacheTableEntry(char * id, UINT y, UINT z) {', 'void * FileManager::getCacheTableEntry(size_t id, UINT y, UINT z) {'),
        ('BOOL FileManager::initCacheTableEntry(char * path) {', 'BOOL FileManager::initCacheTableEntry(size_t path) {'),
        ('#include "FileTypeReaders.hpp"', '#include "FileTypeReaders.hpp"\n#include "WideStage.hpp"'),
        ('g_collisionManager.RelocateTree(reader.cur->colliders[i], (int)reader.cur->colliders[i]);',
         'reader.cur->colliders[i] = (CollisionTreeNode *)LoadCollisionTree(reader.cur->colliders[i], entry->size);'),
        ('RelocateTagRecord(reader.cur->tags[i]);',
         'reader.cur->tags[i] = LoadTagRecord(reader.cur->tags[i], entry->size);'),
        ('operator delete(reader.cur->tags);',
         'FreeLoadedRecords(reader.cur->tags, reader.cur->tagCount);\n\t\t\toperator delete(reader.cur->tags);'),
        ('operator delete(reader.cur->colliders);',
         'FreeLoadedRecords(reader.cur->colliders, reader.cur->colliderCount);\n\t\t\toperator delete(reader.cur->colliders);'),
        ('operator delete(obj->tags);',
         'FreeLoadedRecords(obj->tags, obj->tagCount);\n\t\t\toperator delete(obj->tags);'),
        ('operator delete(obj->colliders);',
         'FreeLoadedRecords(obj->colliders, obj->colliderCount);\n\t\t\toperator delete(obj->colliders);'),
        ('\t\t\t\t\tRelocateModels((void *)SectionData(reader.section, entry), data);\n'
         '\t\t\t\t\treader.cur->models1[i] = new Progress;',
         '\t\t\t\t\tModelNodes built((void *)SectionData(reader.section, entry), data);\n'
         '\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\treader.cur->models1[i] = new Progress;'),
        ('\t\t\t\t\tRelocateModels((void *)SectionData(reader.section, entry), data);\n'
         '\t\t\t\t\treader.cur->models2[i] = new Progress;',
         '\t\t\t\t\tModelNodes built((void *)SectionData(reader.section, entry), data);\n'
         '\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\treader.cur->models2[i] = new Progress;'),
        ('\tEndingFile * demo = (EndingFile *)file;',
         '\tDemoFileDisc * demo = (DemoFileDisc *)file;'),
        ('\tthis->ending.entries = demo->entries;\n\tfor (UINT i = 0; i < this->ending.count; i++) {\n\t\tfor (UINT k = 0; k < 4; k++) {\n\t\t\tif (this->ending.entries[i].players[k] != NULL) {\n\t\t\t\tthis->ending.entries[i].players[k] = (EndingPlayer *)((BYTE *)this->ending.entries[i].players[k] + (UINT)demo);\n\t\t\t\tthis->ending.entries[i].players[k]->trailer = &this->ending.entries[i].players[k]->trailerStart;\n\t\t\t}\n\t\t}\n\t\tif (this->ending.entries[i].cameras != NULL) {\n\t\t\tthis->ending.entries[i].cameras = (EndingCamera *)((BYTE *)this->ending.entries[i].cameras + (UINT)demo);\n\t\t\tfor (UINT t = 0; t < this->ending.entries[i].cameraCount; t++) {\n\t\t\t\tif (this->ending.entries[i].cameras[t].keys != NULL) {\n\t\t\t\t\tthis->ending.entries[i].cameras[t].keys = (BYTE *)this->ending.entries[i].cameras[t].keys + (UINT)demo;\n\t\t\t\t\tRelocateCameraMotion(this->ending.entries[i].cameras[t].keys);\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n\n',
         '\tthis->ending.entries = WideLoadDemo(demo);\n}\n\n'),
        ('\t\treturn (void *)obj->textures1[z];',
         '\t\treturn (void *)(size_t)obj->textures1[z];'),
        ('\t\t\treturn (void *)this->ending.textures[z];',
         '\t\t\treturn (void *)(size_t)this->ending.textures[z];'),
    ],
    "JSRF/Files/FontGarageFiles.cpp": [
        ('reader.cur->modelData = (void * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->modelData = (void * __ptr32 *)operator new(section->count * sizeof(*reader.cur->modelData));'),
        ('reader.cur->animations = (void * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->animations = (void * __ptr32 *)operator new(section->count * sizeof(*reader.cur->animations));'),
        ('reader.cur->extras_MAYBE = (void * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->extras_MAYBE = (void * __ptr32 *)operator new(section->count * sizeof(*reader.cur->extras_MAYBE));'),
        ('reader.cur->models = (Progress * __ptr32 *)operator new(section->count * 4);',
         'reader.cur->models = (Progress * __ptr32 *)operator new(section->count * sizeof(*reader.cur->models));'),
        ('\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->fonts.file);\n'
         '\t\t\tFileSectionEntry * entry = &((FileSection *)this->fonts.file)->first;\n'
         '\t\t\tDWORD * out = this->fonts.textures;\n'
         '\t\t\tfor (int n = 6; n != 0; n--) {\n'
         '\t\t\t\t*out = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\tout++;',
         '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\tFileSectionEntry * entry = &((FileSection *)this->fonts.file)->first;\n'
          '\t\t\tDWORD * out = this->fonts.textures;\n'
          '\t\t\tfor (int n = 6; n != 0; n--) {\n'
          '\t\t\t\t*out = g_textureSlots.ParseTexture((void *)SectionData((FileSection *)this->fonts.file, entry));\n'
          '\t\t\t\tentry = SectionNext((FileSection *)this->fonts.file, entry);\n'
          '\t\t\t\tout++;'),
        ('\tcase 2:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)reader.file);\n'
         '\t\t\treader.entry = &((FileSection *)reader.file)->first;\n'
         '\t\t\treader.state = 4;',
         '\tcase 2:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\treader.entry = &((FileSection *)reader.file)->first;\n'
          '\t\t\treader.state = 4;'),
        ('\tcase 5:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 5:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->modelData[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->modelData[i] = (void *)SectionData(reader.section, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->modelDataCount++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->modelDataCount++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 8:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 8:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->animations[i] = (void *)entry->offset;\n'
         '\t\t\t\t\tRelocateEntries(reader.cur->animations[i]);',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->animations[i] = (void *)SectionData(reader.section, entry);\n'
          '\t\t\t\t\tRelocateEntries(reader.cur->animations[i]);'),
        ('\t\t\t\treader.cur->animationCount++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->animationCount++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 11:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 11:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->extras_MAYBE[i] = (void *)entry->offset;\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->extras_MAYBE[i] = (void *)SectionData(reader.section, entry);\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->extraCount_MAYBE++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->extraCount_MAYBE++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0xE:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)reader.file);\n'
         '\t\t\treader.entry = &((FileSection *)reader.file)->first;\n'
         '\t\t\treader.state = 0x10;',
         '\tcase 0xE:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\treader.entry = &((FileSection *)reader.file)->first;\n'
          '\t\t\treader.state = 0x10;'),
        ('\tcase 17:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tentry = &reader.section->first;',
         '\tcase 17:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tentry = &reader.section->first;'),
        ('\t\t\tdo {\n'
         '\t\t\t\treader.cur->textures1[i] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t\treader.cur->textures1Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\tdo {\n'
          '\t\t\t\treader.cur->textures1[i] = g_textureSlots.ParseTexture((void *)SectionData(reader.section, entry));\n'
          '\t\t\t\treader.cur->textures1Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 20:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tsection = reader.section;',
         '\tcase 20:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tsection = reader.section;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\treader.cur->textures2[i] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t\t} else {',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\treader.cur->textures2[i] = g_textureSlots.ParseTexture((void *)SectionData(reader.section, entry));\n'
          '\t\t\t\t} else {'),
        ('\t\t\t\treader.cur->textures2Count++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->textures2Count++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('\tcase 0x17:\n'
         '\t\treader.section = (FileSection *)reader.entry->offset;\n'
         '\t\treader.entry = (FileSectionEntry *)reader.entry->next;\n'
         '\t\tRelocateSection(reader.section);\n'
         '\t\tsection = reader.section;',
         '\tcase 0x17:\n'
          '\t\treader.section = (FileSection *)SectionData((FileSection *)reader.file, reader.entry);\n'
          '\t\treader.entry = SectionNext((FileSection *)reader.file, reader.entry);\n'
          '\t\tsection = reader.section;'),
        ('\t\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\t\tdata = (BYTE *)entry->offset + 0x10;\n'
         '\t\t\t\t\tRelocateModels((void *)entry->offset, data);\n'
         '\t\t\t\t\treader.cur->models[i] = new Progress;',
         '\t\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\t\tdata = (BYTE *)SectionData(reader.section, entry) + 0x10;\n'
          '\t\t\t\t\tRelocateModels((void *)SectionData(reader.section, entry), data);\n'
          '\t\t\t\t\treader.cur->models[i] = new Progress;'),
        ('\t\t\t\treader.cur->modelCount++;\n'
         '\t\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t\t\ti++;',
         '\t\t\t\treader.cur->modelCount++;\n'
          '\t\t\t\tentry = SectionNext(reader.section, entry);\n'
          '\t\t\t\ti++;'),
        ('RelocateEntries(reader.cur->animations[i]);',
         'reader.cur->animations[i] = WideLoadMotion((const MotionDisc *)reader.cur->animations[i]);'),
        ('\t\t\t\t\tRelocateModels((void *)SectionData(reader.section, entry), data);\n'
         '\t\t\t\t\treader.cur->models[i] = new Progress;',
         '\t\t\t\t\tModelNodes built((void *)SectionData(reader.section, entry), data);\n'
         '\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\treader.cur->models[i] = new Progress;'),
        ('\t\t\tcase 0: return (void *)obj->textures1[z];',
         '\t\t\tcase 0: return (void *)(size_t)obj->textures1[z];'),
        ('\t\t\tcase 1: return (void *)obj->textures2[z];',
         '\t\t\tcase 1: return (void *)(size_t)obj->textures2[z];'),
    ],
    "JSRF/Files/IconAndSprNormLoaders.cpp": [
        ('this->sprNormPending->data = (void * __ptr32 *)operator new(section->count << 2);',
         'this->sprNormPending->data = (void * __ptr32 *)operator new(section->count * sizeof(*this->sprNormPending->data));'),
        ('this->sprNormPending->sprites = (void * __ptr32 *)operator new(section->count << 2);',
         'this->sprNormPending->sprites = (void * __ptr32 *)operator new(section->count * sizeof(*this->sprNormPending->sprites));'),
        ('this->sprNormPending->models = (Progress * __ptr32 *)operator new(section->count << 2);',
         'this->sprNormPending->models = (Progress * __ptr32 *)operator new(section->count * sizeof(*this->sprNormPending->models));'),
        ('BOOL FileManager::readCharIcon() {\n'
         '\tchar path[256];\n'
         '\tFileSection * section;\n'
         '\tFileSectionEntry * entry;\n'
         '\tswitch (this->iconReadState) {\n'
         '\tcase 0:\n'
         '\t\tthis->iconReadState = 1;\n'
         '\tcase 1:\n'
         '\t\tentry = this->iconNextSection;\n'
         '\t\tthis->iconSection = (FileSection *)entry->offset;\n'
         '\t\tthis->iconNextSection = (FileSectionEntry *)entry->next;\n'
         '\t\tRelocateSection(this->iconSection);\n'
         '\t\tsection = this->iconSection;\n'
         '\t\tentry = &section->first;\n'
         '\t\tthis->iconReadState = 2;\n'
         '\tcase 2:\n'
         '\t\tfor (UINT j = 0; j < 2; j++) {\n'
         '\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->pendingIcon->textureKeys[j] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->textureKeys[j] = 0;\n'
         '\t\t\t}\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 3;\n'
         '\t\tbreak;\n'
         '\tcase 3:\n'
         '\t\tthis->iconReadState = 4;\n'
         '\tcase 4:\n'
         '\t\tentry = this->iconNextSection;\n'
         '\t\tthis->iconSection = (FileSection *)entry->offset;\n'
         '\t\tthis->iconNextSection = (FileSectionEntry *)entry->next;\n'
         '\t\tRelocateSection(this->iconSection);\n'
         '\t\tsection = this->iconSection;\n'
         '\t\tentry = &section->first;\n'
         '\t\tthis->iconReadState = 5;\n'
         '\tcase 5:\n'
         '\t\tfor (UINT j = 0; j < 3; j++) {\n'
         '\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->pendingIcon->data[j] = operator new(entry->size * 4);\n'
         '\t\t\t\tmemcpy(this->pendingIcon->data[j], (void *)entry->offset, entry->size);\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->data[j] = NULL;\n'
         '\t\t\t}\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 6;\n'
         '\t\tbreak;\n'
         '\tcase 6:\n'
         '\t\tthis->iconReadState = 7;\n'
         '\tcase 7:\n'
         '\t\tentry = this->iconNextSection;\n'
         '\t\tthis->iconSection = (FileSection *)entry->offset;\n'
         '\t\tthis->iconNextSection = (FileSectionEntry *)entry->next;\n'
         '\t\tRelocateSection(this->iconSection);\n'
         '\t\tsection = this->iconSection;\n'
         '\t\tentry = &section->first;\n'
         '\t\tthis->iconReadState = 8;\n'
         '\tcase 8:\n'
         '\t\tfor (UINT j = 0; j < 3; j++) {\n'
         '\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tvoid * node = (void *)(entry->offset + 0x10);\n'
         '\t\t\t\tRelocateModels((void *)entry->offset, node);\n'
         '\t\t\t\tthis->pendingIcon->models[j] = new Progress;\n'
         '\t\t\t\tthis->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);\n'
         '\t\t\t\tthis->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];\n'
         '\t\t\t\tthis->pendingIcon->models[j]->flags &= ~1;\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->models[j] = NULL;\n'
         '\t\t\t}\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 9;\n'
         '\t\tbreak;\n'
         '\tcase 9:\n'
         '\t\tthis->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;\n'
         '\t\t*this->ptrToNextOfLastIcon = this->pendingIcon;\n'
         '\t\tthis->ptrToNextOfLastIcon = &this->pendingIcon->next;\n'
         '\t\tthis->pendingIcon = NULL;\n'
         '\t\tVirtualFree(this->iconFileBuf, 0, MEM_RELEASE);',
         'BOOL FileManager::readCharIcon() {\n'
          '\tchar path[256];\n'
          '\tFileSection * section;\n'
          '\tFileSectionEntry * entry;\n'
          '\tswitch (this->iconReadState) {\n'
          '\tcase 0:\n'
          '\t\tthis->iconReadState = 1;\n'
          '\tcase 1:\n'
          '\t\tentry = this->iconNextSection;\n'
          '\t\tthis->iconSection = (FileSection *)SectionData((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tthis->iconNextSection = SectionNext((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tsection = this->iconSection;\n'
          '\t\tentry = &section->first;\n'
          '\t\tthis->iconReadState = 2;\n'
          '\tcase 2:\n'
          '\t\tfor (UINT j = 0; j < 2; j++) {\n'
          '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->pendingIcon->textureKeys[j] = g_textureSlots.ParseTexture((void *)SectionData(this->iconSection, entry));\n'
          '\t\t\t} else {\n'
          '\t\t\t\tthis->pendingIcon->textureKeys[j] = 0;\n'
          '\t\t\t}\n'
          '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
          '\t\t}\n'
          '\t\tthis->iconReadState = 3;\n'
          '\t\tbreak;\n'
          '\tcase 3:\n'
          '\t\tthis->iconReadState = 4;\n'
          '\tcase 4:\n'
          '\t\tentry = this->iconNextSection;\n'
          '\t\tthis->iconSection = (FileSection *)SectionData((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tthis->iconNextSection = SectionNext((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tsection = this->iconSection;\n'
          '\t\tentry = &section->first;\n'
          '\t\tthis->iconReadState = 5;\n'
          '\tcase 5:\n'
          '\t\tfor (UINT j = 0; j < 3; j++) {\n'
          '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->pendingIcon->data[j] = operator new(entry->size * 4);\n'
          '\t\t\t\tmemcpy(this->pendingIcon->data[j], (void *)SectionData(this->iconSection, entry), entry->size);\n'
          '\t\t\t} else {\n'
          '\t\t\t\tthis->pendingIcon->data[j] = NULL;\n'
          '\t\t\t}\n'
          '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
          '\t\t}\n'
          '\t\tthis->iconReadState = 6;\n'
          '\t\tbreak;\n'
          '\tcase 6:\n'
          '\t\tthis->iconReadState = 7;\n'
          '\tcase 7:\n'
          '\t\tentry = this->iconNextSection;\n'
          '\t\tthis->iconSection = (FileSection *)SectionData((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tthis->iconNextSection = SectionNext((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tsection = this->iconSection;\n'
          '\t\tentry = &section->first;\n'
          '\t\tthis->iconReadState = 8;\n'
          '\tcase 8:\n'
          '\t\tfor (UINT j = 0; j < 3; j++) {\n'
          '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tvoid * node = (void *)((BYTE *)SectionData(this->iconSection, entry) + 0x10);\n'
          '\t\t\t\tRelocateModels((void *)SectionData(this->iconSection, entry), node);\n'
          '\t\t\t\tthis->pendingIcon->models[j] = new Progress;\n'
          '\t\t\t\tthis->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);\n'
          '\t\t\t\tthis->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];\n'
          '\t\t\t\tthis->pendingIcon->models[j]->flags &= ~1;\n'
          '\t\t\t} else {\n'
          '\t\t\t\tthis->pendingIcon->models[j] = NULL;\n'
          '\t\t\t}\n'
          '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
          '\t\t}\n'
          '\t\tthis->iconReadState = 9;\n'
          '\t\tbreak;\n'
          '\tcase 9:\n'
          '\t\tthis->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;\n'
          '\t\t*this->ptrToNextOfLastIcon = this->pendingIcon;\n'
          '\t\tthis->ptrToNextOfLastIcon = &this->pendingIcon->next;\n'
          '\t\tthis->pendingIcon = NULL;\n'
          '\t\tVirtualFree(this->iconFileBuf, 0, MEM_RELEASE);'),
        ('\tcase 0xB:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->iconFileBuf);\n'
         '\t\t\tthis->iconNextSection = &((FileSection *)this->iconFileBuf)->first;\n'
         '\t\t\tthis->iconReadState = 0;',
         '\tcase 0xB:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\tthis->iconNextSection = &((FileSection *)this->iconFileBuf)->first;\n'
          '\t\t\tthis->iconReadState = 0;'),
        ('BOOL FileManager::readCurrentCharIcon_MAYBE() {\n'
         '\tchar path[256];\n'
         '\tFileSection * section;\n'
         '\tFileSectionEntry * entry;\n'
         '\tswitch (this->iconReadState) {\n'
         '\tcase 0:\n'
         '\t\tthis->iconReadState = 1;\n'
         '\tcase 1:\n'
         '\t\tentry = this->iconNextSection;\n'
         '\t\tthis->iconSection = (FileSection *)entry->offset;\n'
         '\t\tthis->iconNextSection = (FileSectionEntry *)entry->next;\n'
         '\t\tRelocateSection(this->iconSection);\n'
         '\t\tsection = this->iconSection;\n'
         '\t\tentry = &section->first;\n'
         '\t\tthis->iconReadState = 2;\n'
         '\tcase 2:\n'
         '\t\tfor (UINT j = 0; j < 2; j++) {\n'
         '\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->pendingIcon->textureKeys[j] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->textureKeys[j] = 0;\n'
         '\t\t\t}\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 3;\n'
         '\t\tbreak;\n'
         '\tcase 3:\n'
         '\t\tthis->iconReadState = 4;\n'
         '\tcase 4:\n'
         '\t\tentry = this->iconNextSection;\n'
         '\t\tthis->iconSection = (FileSection *)entry->offset;\n'
         '\t\tthis->iconNextSection = (FileSectionEntry *)entry->next;\n'
         '\t\tRelocateSection(this->iconSection);\n'
         '\t\tsection = this->iconSection;\n'
         '\t\tentry = &section->first;\n'
         '\t\tthis->iconReadState = 5;\n'
         '\tcase 5:\n'
         '\t\tfor (UINT j = 0; j < 3; j++) {\n'
         '\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->pendingIcon->data[j] = operator new(entry->size * 4);\n'
         '\t\t\t\tmemcpy(this->pendingIcon->data[j], (void *)entry->offset, entry->size);\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->data[j] = NULL;\n'
         '\t\t\t}\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 6;\n'
         '\t\tbreak;\n'
         '\tcase 6:\n'
         '\t\tthis->iconReadState = 7;\n'
         '\tcase 7:\n'
         '\t\tentry = this->iconNextSection;\n'
         '\t\tthis->iconSection = (FileSection *)entry->offset;\n'
         '\t\tthis->iconNextSection = (FileSectionEntry *)entry->next;\n'
         '\t\tRelocateSection(this->iconSection);\n'
         '\t\tsection = this->iconSection;\n'
         '\t\tentry = &section->first;\n'
         '\t\tthis->iconReadState = 8;\n'
         '\tcase 8:\n'
         '\t\tfor (UINT j = 0; j < 3; j++) {\n'
         '\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tvoid * node = (void *)(entry->offset + 0x10);\n'
         '\t\t\t\tRelocateModels((void *)entry->offset, node);\n'
         '\t\t\t\tthis->pendingIcon->models[j] = new Progress;\n'
         '\t\t\t\tthis->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);\n'
         '\t\t\t\tthis->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];\n'
         '\t\t\t\tthis->pendingIcon->models[j]->flags &= ~1;\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->models[j] = NULL;\n'
         '\t\t\t}\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 9;\n'
         '\t\tbreak;\n'
         '\tcase 9:\n'
         '\t\tthis->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;\n'
         '\t\t*this->ptrToNextOfLastIcon = this->pendingIcon;\n'
         '\t\tthis->ptrToNextOfLastIcon = &this->pendingIcon->next;\n'
         '\t\tthis->pendingIcon = NULL;\n'
         '\t\tVirtualFree(this->iconFileBuf, 0, MEM_RELEASE);',
         'BOOL FileManager::readCurrentCharIcon_MAYBE() {\n'
          '\tchar path[256];\n'
          '\tFileSection * section;\n'
          '\tFileSectionEntry * entry;\n'
          '\tswitch (this->iconReadState) {\n'
          '\tcase 0:\n'
          '\t\tthis->iconReadState = 1;\n'
          '\tcase 1:\n'
          '\t\tentry = this->iconNextSection;\n'
          '\t\tthis->iconSection = (FileSection *)SectionData((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tthis->iconNextSection = SectionNext((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tsection = this->iconSection;\n'
          '\t\tentry = &section->first;\n'
          '\t\tthis->iconReadState = 2;\n'
          '\tcase 2:\n'
          '\t\tfor (UINT j = 0; j < 2; j++) {\n'
          '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->pendingIcon->textureKeys[j] = g_textureSlots.ParseTexture((void *)SectionData(this->iconSection, entry));\n'
          '\t\t\t} else {\n'
          '\t\t\t\tthis->pendingIcon->textureKeys[j] = 0;\n'
          '\t\t\t}\n'
          '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
          '\t\t}\n'
          '\t\tthis->iconReadState = 3;\n'
          '\t\tbreak;\n'
          '\tcase 3:\n'
          '\t\tthis->iconReadState = 4;\n'
          '\tcase 4:\n'
          '\t\tentry = this->iconNextSection;\n'
          '\t\tthis->iconSection = (FileSection *)SectionData((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tthis->iconNextSection = SectionNext((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tsection = this->iconSection;\n'
          '\t\tentry = &section->first;\n'
          '\t\tthis->iconReadState = 5;\n'
          '\tcase 5:\n'
          '\t\tfor (UINT j = 0; j < 3; j++) {\n'
          '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->pendingIcon->data[j] = operator new(entry->size * 4);\n'
          '\t\t\t\tmemcpy(this->pendingIcon->data[j], (void *)SectionData(this->iconSection, entry), entry->size);\n'
          '\t\t\t} else {\n'
          '\t\t\t\tthis->pendingIcon->data[j] = NULL;\n'
          '\t\t\t}\n'
          '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
          '\t\t}\n'
          '\t\tthis->iconReadState = 6;\n'
          '\t\tbreak;\n'
          '\tcase 6:\n'
          '\t\tthis->iconReadState = 7;\n'
          '\tcase 7:\n'
          '\t\tentry = this->iconNextSection;\n'
          '\t\tthis->iconSection = (FileSection *)SectionData((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tthis->iconNextSection = SectionNext((FileSection *)this->iconFileBuf, entry);\n'
          '\t\tsection = this->iconSection;\n'
          '\t\tentry = &section->first;\n'
          '\t\tthis->iconReadState = 8;\n'
          '\tcase 8:\n'
          '\t\tfor (UINT j = 0; j < 3; j++) {\n'
          '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tvoid * node = (void *)((BYTE *)SectionData(this->iconSection, entry) + 0x10);\n'
          '\t\t\t\tRelocateModels((void *)SectionData(this->iconSection, entry), node);\n'
          '\t\t\t\tthis->pendingIcon->models[j] = new Progress;\n'
          '\t\t\t\tthis->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);\n'
          '\t\t\t\tthis->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];\n'
          '\t\t\t\tthis->pendingIcon->models[j]->flags &= ~1;\n'
          '\t\t\t} else {\n'
          '\t\t\t\tthis->pendingIcon->models[j] = NULL;\n'
          '\t\t\t}\n'
          '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
          '\t\t}\n'
          '\t\tthis->iconReadState = 9;\n'
          '\t\tbreak;\n'
          '\tcase 9:\n'
          '\t\tthis->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;\n'
          '\t\t*this->ptrToNextOfLastIcon = this->pendingIcon;\n'
          '\t\tthis->ptrToNextOfLastIcon = &this->pendingIcon->next;\n'
          '\t\tthis->pendingIcon = NULL;\n'
          '\t\tVirtualFree(this->iconFileBuf, 0, MEM_RELEASE);'),
        ('\tcase 0xC:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->iconFileBuf);\n'
         '\t\t\tthis->iconNextSection = &((FileSection *)this->iconFileBuf)->first;\n'
         '\t\t\tthis->iconReadState = 0;',
         '\tcase 0xC:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\tthis->iconNextSection = &((FileSection *)this->iconFileBuf)->first;\n'
          '\t\t\tthis->iconReadState = 0;'),
        ('\tcase 2:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->sprNormFileBuf);\n'
         '\t\t\tthis->sprNormNextSection = &((FileSection *)this->sprNormFileBuf)->first;\n'
         '\t\t\tthis->sprNormReadState = 4;',
         '\tcase 2:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\tthis->sprNormNextSection = &((FileSection *)this->sprNormFileBuf)->first;\n'
          '\t\t\tthis->sprNormReadState = 4;'),
        ('\tcase 5:\n'
         '\t\tthis->sprNormSection = (FileSection *)this->sprNormNextSection->offset;\n'
         '\t\tthis->sprNormNextSection = (FileSectionEntry *)this->sprNormNextSection->next;\n'
         '\t\tRelocateSection(this->sprNormSection);\n'
         '\t\tentry = &this->sprNormSection->first;',
         '\tcase 5:\n'
          '\t\tthis->sprNormSection = (FileSection *)SectionData((FileSection *)this->sprNormFileBuf, this->sprNormNextSection);\n'
          '\t\tthis->sprNormNextSection = SectionNext((FileSection *)this->sprNormFileBuf, this->sprNormNextSection);\n'
          '\t\tentry = &this->sprNormSection->first;'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->sprNormPending->data[j] = (void *)entry->offset;\n'
         '\t\t\t} else {',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->sprNormPending->data[j] = (void *)SectionData(this->sprNormSection, entry);\n'
          '\t\t\t} else {'),
        ('\t\t\tthis->sprNormPending->dataCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->sprNormPending->dataCount++;\n'
          '\t\t\tentry = SectionNext(this->sprNormSection, entry);\n'
          '\t\t}'),
        ('\tcase 8:\n'
         '\t\tthis->sprNormSection = (FileSection *)this->sprNormNextSection->offset;\n'
         '\t\tthis->sprNormNextSection = (FileSectionEntry *)this->sprNormNextSection->next;\n'
         '\t\tRelocateSection(this->sprNormSection);\n'
         '\t\tentry = &this->sprNormSection->first;',
         '\tcase 8:\n'
          '\t\tthis->sprNormSection = (FileSection *)SectionData((FileSection *)this->sprNormFileBuf, this->sprNormNextSection);\n'
          '\t\tthis->sprNormNextSection = SectionNext((FileSection *)this->sprNormFileBuf, this->sprNormNextSection);\n'
          '\t\tentry = &this->sprNormSection->first;'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->sprNormPending->sprites[j] = (void *)entry->offset;\n'
         '\t\t\t\tRelocateEntries(this->sprNormPending->sprites[j]);',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->sprNormPending->sprites[j] = (void *)SectionData(this->sprNormSection, entry);\n'
          '\t\t\t\tRelocateEntries(this->sprNormPending->sprites[j]);'),
        ('\t\t\tthis->sprNormPending->spriteCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->sprNormPending->spriteCount++;\n'
          '\t\t\tentry = SectionNext(this->sprNormSection, entry);\n'
          '\t\t}'),
        ('\tcase 0xB:\n'
         '\t\tif (this->CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->sprNormFileBuf);\n'
         '\t\t\tthis->sprNormNextSection = &((FileSection *)this->sprNormFileBuf)->first;\n'
         '\t\t\tthis->sprNormReadState = 0xD;',
         '\tcase 0xB:\n'
          '\t\tif (this->CacheHeldFile()) {\n'
          '\t\t\tthis->sprNormNextSection = &((FileSection *)this->sprNormFileBuf)->first;\n'
          '\t\t\tthis->sprNormReadState = 0xD;'),
        ('\tcase 0xE:\n'
         '\t\tthis->sprNormSection = (FileSection *)this->sprNormNextSection->offset;\n'
         '\t\tthis->sprNormNextSection = (FileSectionEntry *)this->sprNormNextSection->next;\n'
         '\t\tRelocateSection(this->sprNormSection);\n'
         '\t\tentry = &this->sprNormSection->first;',
         '\tcase 0xE:\n'
          '\t\tthis->sprNormSection = (FileSection *)SectionData((FileSection *)this->sprNormFileBuf, this->sprNormNextSection);\n'
          '\t\tthis->sprNormNextSection = SectionNext((FileSection *)this->sprNormFileBuf, this->sprNormNextSection);\n'
          '\t\tentry = &this->sprNormSection->first;'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->sprNormPending->textures[j] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t}\n'
         '\t\t\tthis->sprNormPending->textureCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->sprNormPending->textures[j] = g_textureSlots.ParseTexture((void *)SectionData(this->sprNormSection, entry));\n'
          '\t\t\t}\n'
          '\t\t\tthis->sprNormPending->textureCount++;\n'
          '\t\t\tentry = SectionNext(this->sprNormSection, entry);\n'
          '\t\t}'),
        ('\tcase 0x11:\n'
         '\t\tthis->sprNormSection = (FileSection *)this->sprNormNextSection->offset;\n'
         '\t\tthis->sprNormNextSection = (FileSectionEntry *)this->sprNormNextSection->next;\n'
         '\t\tRelocateSection(this->sprNormSection);\n'
         '\t\tsection = this->sprNormSection;',
         '\tcase 0x11:\n'
          '\t\tthis->sprNormSection = (FileSection *)SectionData((FileSection *)this->sprNormFileBuf, this->sprNormNextSection);\n'
          '\t\tthis->sprNormNextSection = SectionNext((FileSection *)this->sprNormFileBuf, this->sprNormNextSection);\n'
          '\t\tsection = this->sprNormSection;'),
        ('\t\t\tif (sized->size != 0) {\n'
         '\t\t\t\tFileSection * model = (FileSection *)sized->offset;\n'
         '\t\t\t\ttotal += model->count;\n'
         '\t\t\t}\n'
         '\t\t\tsized = (FileSectionEntry *)sized->next;\n'
         '\t\t}',
         '\t\t\tif (sized->size != 0) {\n'
          '\t\t\t\tFileSection * model = (FileSection *)SectionData(this->sprNormSection, sized);\n'
          '\t\t\t\ttotal += model->count;\n'
          '\t\t\t}\n'
          '\t\t\tsized = SectionNext(this->sprNormSection, sized);\n'
          '\t\t}'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tvoid * nodes = (void *)(entry->offset + 0x10);\n'
         '\t\t\t\tRelocateModels((void *)entry->offset, nodes);\n'
         '\t\t\t\tthis->sprNormPending->models[i] = new Progress;',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tvoid * nodes = (void *)((BYTE *)SectionData(this->sprNormSection, entry) + 0x10);\n'
          '\t\t\t\tRelocateModels((void *)SectionData(this->sprNormSection, entry), nodes);\n'
          '\t\t\t\tthis->sprNormPending->models[i] = new Progress;'),
        ('\t\t\tthis->sprNormPending->modelCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->sprNormPending->modelCount++;\n'
          '\t\t\tentry = SectionNext(this->sprNormSection, entry);\n'
          '\t\t}'),
        ('RelocateEntries(this->sprNormPending->sprites[j]);',
         'this->sprNormPending->sprites[j] = WideLoadMotion((const MotionDisc *)this->sprNormPending->sprites[j]);'),
        ('\t\t\t\tRelocateModels((void *)SectionData(this->iconSection, entry), node);\n'
         '\t\t\t\tthis->pendingIcon->models[j] = new Progress;\n'
         '\t\t\t\tthis->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);\n'
         '\t\t\t\tthis->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];\n'
         '\t\t\t\tthis->pendingIcon->models[j]->flags &= ~1;\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->models[j] = NULL;\n'
         '\t\t\t}\n'
         '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 9;\n'
         '\t\tbreak;\n'
         '\tcase 9:\n'
         '\t\tthis->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;\n'
         '\t\t*this->ptrToNextOfLastIcon = this->pendingIcon;\n'
         '\t\tthis->ptrToNextOfLastIcon = &this->pendingIcon->next;\n'
         '\t\tthis->pendingIcon = NULL;\n'
         '\t\tVirtualFree(this->iconFileBuf, 0, MEM_RELEASE);\n'
         '\t\tthis->iconFileBuf = NULL;\n'
         '\t\tthis->iconReadState = 0xC;',
         '\t\t\t\tModelNodes built((void *)SectionData(this->iconSection, entry), node);\n'
         '\t\t\t\tnode = (void *)built.nodes;\n'
         '\t\t\t\tthis->pendingIcon->models[j] = new Progress;\n'
         '\t\t\t\tthis->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);\n'
         '\t\t\t\tthis->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];\n'
         '\t\t\t\tthis->pendingIcon->models[j]->flags &= ~1;\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->models[j] = NULL;\n'
         '\t\t\t}\n'
         '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 9;\n'
         '\t\tbreak;\n'
         '\tcase 9:\n'
         '\t\tthis->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;\n'
         '\t\t*this->ptrToNextOfLastIcon = this->pendingIcon;\n'
         '\t\tthis->ptrToNextOfLastIcon = &this->pendingIcon->next;\n'
         '\t\tthis->pendingIcon = NULL;\n'
         '\t\tVirtualFree(this->iconFileBuf, 0, MEM_RELEASE);\n'
         '\t\tthis->iconFileBuf = NULL;\n'
         '\t\tthis->iconReadState = 0xC;'),
        ('\t\t\t\tRelocateModels((void *)SectionData(this->iconSection, entry), node);\n'
         '\t\t\t\tthis->pendingIcon->models[j] = new Progress;\n'
         '\t\t\t\tthis->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);\n'
         '\t\t\t\tthis->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];\n'
         '\t\t\t\tthis->pendingIcon->models[j]->flags &= ~1;\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->models[j] = NULL;\n'
         '\t\t\t}\n'
         '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 9;\n'
         '\t\tbreak;\n'
         '\tcase 9:\n'
         '\t\tthis->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;\n'
         '\t\t*this->ptrToNextOfLastIcon = this->pendingIcon;\n'
         '\t\tthis->ptrToNextOfLastIcon = &this->pendingIcon->next;\n'
         '\t\tthis->pendingIcon = NULL;\n'
         '\t\tVirtualFree(this->iconFileBuf, 0, MEM_RELEASE);\n'
         '\t\tthis->iconFileBuf = NULL;\n'
         '\t\tthis->iconReadState = 10;',
         '\t\t\t\tModelNodes built((void *)SectionData(this->iconSection, entry), node);\n'
         '\t\t\t\tnode = (void *)built.nodes;\n'
         '\t\t\t\tthis->pendingIcon->models[j] = new Progress;\n'
         '\t\t\t\tthis->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);\n'
         '\t\t\t\tthis->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];\n'
         '\t\t\t\tthis->pendingIcon->models[j]->flags &= ~1;\n'
         '\t\t\t} else {\n'
         '\t\t\t\tthis->pendingIcon->models[j] = NULL;\n'
         '\t\t\t}\n'
         '\t\t\tentry = SectionNext(this->iconSection, entry);\n'
         '\t\t}\n'
         '\t\tthis->iconReadState = 9;\n'
         '\t\tbreak;\n'
         '\tcase 9:\n'
         '\t\tthis->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;\n'
         '\t\t*this->ptrToNextOfLastIcon = this->pendingIcon;\n'
         '\t\tthis->ptrToNextOfLastIcon = &this->pendingIcon->next;\n'
         '\t\tthis->pendingIcon = NULL;\n'
         '\t\tVirtualFree(this->iconFileBuf, 0, MEM_RELEASE);\n'
         '\t\tthis->iconFileBuf = NULL;\n'
         '\t\tthis->iconReadState = 10;'),
        ('\t\t\t\tRelocateModels((void *)SectionData(this->sprNormSection, entry), nodes);\n'
         '\t\t\t\tthis->sprNormPending->models[i] = new Progress;',
         '\t\t\t\tModelNodes built((void *)SectionData(this->sprNormSection, entry), nodes);\n'
         '\t\t\t\tnodes = (void *)built.nodes;\n'
         '\t\t\t\tthis->sprNormPending->models[i] = new Progress;'),
        ('\t\t\treturn (void *)files->textures[z];',
         '\t\t\treturn (void *)(size_t)files->textures[z];'),
    ],
    "JSRF/Files/MapStageLoaders.cpp": [
        ('this->mapPending->data = (void * __ptr32 *)operator new(section->count * 4);',
         'this->mapPending->data = (void * __ptr32 *)operator new(section->count * sizeof(*this->mapPending->data));'),
        ('this->mapPending->sprites = (void * __ptr32 *)operator new(section->count * 4);',
         'this->mapPending->sprites = (void * __ptr32 *)operator new(section->count * sizeof(*this->mapPending->sprites));'),
        ('this->mapPending->binTable = (void * __ptr32 *)operator new(section->count * 4);',
         'this->mapPending->binTable = (void * __ptr32 *)operator new(section->count * sizeof(*this->mapPending->binTable));'),
        ('this->mapPending->models = (Progress * __ptr32 *)operator new(section->count * 4);',
         'this->mapPending->models = (Progress * __ptr32 *)operator new(section->count * sizeof(*this->mapPending->models));'),
        ('\tcase 2:\n'
         '\t\tif (CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->mapFile);\n'
         '\t\t\tthis->mapNextSection = &((FileSection *)this->mapFile)->first;\n'
         '\t\t\tthis->mapState = 4;',
         '\tcase 2:\n'
          '\t\tif (CacheHeldFile()) {\n'
          '\t\t\tthis->mapNextSection = &((FileSection *)this->mapFile)->first;\n'
          '\t\t\tthis->mapState = 4;'),
        ('\tcase 5:\n'
         '\t\tthis->mapSection = (FileSection *)this->mapNextSection->offset;\n'
         '\t\tthis->mapNextSection = (FileSectionEntry *)this->mapNextSection->next;\n'
         '\t\tRelocateSection(this->mapSection);\n'
         '\t\tentry = &this->mapSection->first;',
         '\tcase 5:\n'
          '\t\tthis->mapSection = (FileSection *)SectionData((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tthis->mapNextSection = SectionNext((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tentry = &this->mapSection->first;'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->mapPending->data[i] = (void *)entry->offset;\n'
         '\t\t\t} else {',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->mapPending->data[i] = (void *)SectionData(this->mapSection, entry);\n'
          '\t\t\t} else {'),
        ('\t\t\tthis->mapPending->dataCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->mapPending->dataCount++;\n'
          '\t\t\tentry = SectionNext(this->mapSection, entry);\n'
          '\t\t}'),
        ('\tcase 8:\n'
         '\t\tthis->mapSection = (FileSection *)this->mapNextSection->offset;\n'
         '\t\tthis->mapNextSection = (FileSectionEntry *)this->mapNextSection->next;\n'
         '\t\tRelocateSection(this->mapSection);\n'
         '\t\tentry = &this->mapSection->first;',
         '\tcase 8:\n'
          '\t\tthis->mapSection = (FileSection *)SectionData((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tthis->mapNextSection = SectionNext((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tentry = &this->mapSection->first;'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->mapPending->sprites[i] = (void *)entry->offset;\n'
         '\t\t\t\tRelocateEntries(this->mapPending->sprites[i]);',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->mapPending->sprites[i] = (void *)SectionData(this->mapSection, entry);\n'
          '\t\t\t\tRelocateEntries(this->mapPending->sprites[i]);'),
        ('\t\t\tthis->mapPending->spriteCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->mapPending->spriteCount++;\n'
          '\t\t\tentry = SectionNext(this->mapSection, entry);\n'
          '\t\t}'),
        ('\tcase 0xB:\n'
         '\t\tthis->mapSection = (FileSection *)this->mapNextSection->offset;\n'
         '\t\tthis->mapNextSection = (FileSectionEntry *)this->mapNextSection->next;\n'
         '\t\tRelocateSection(this->mapSection);\n'
         '\t\tentry = &this->mapSection->first;',
         '\tcase 0xB:\n'
          '\t\tthis->mapSection = (FileSection *)SectionData((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tthis->mapNextSection = SectionNext((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tentry = &this->mapSection->first;'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->mapPending->binTable[i] = (void *)entry->offset;\n'
         '\t\t\t} else {',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->mapPending->binTable[i] = (void *)SectionData(this->mapSection, entry);\n'
          '\t\t\t} else {'),
        ('\t\t\tthis->mapPending->binTableCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->mapPending->binTableCount++;\n'
          '\t\t\tentry = SectionNext(this->mapSection, entry);\n'
          '\t\t}'),
        ('\tcase 0xE:\n'
         '\t\tif (CacheHeldFile()) {\n'
         '\t\t\tRelocateSection((FileSection *)this->mapFile);\n'
         '\t\t\tthis->mapNextSection = &((FileSection *)this->mapFile)->first;\n'
         '\t\t\tthis->mapState = 0x10;',
         '\tcase 0xE:\n'
          '\t\tif (CacheHeldFile()) {\n'
          '\t\t\tthis->mapNextSection = &((FileSection *)this->mapFile)->first;\n'
          '\t\t\tthis->mapState = 0x10;'),
        ('\tcase 0x11:\n'
         '\t\tthis->mapSection = (FileSection *)this->mapNextSection->offset;\n'
         '\t\tthis->mapNextSection = (FileSectionEntry *)this->mapNextSection->next;\n'
         '\t\tRelocateSection(this->mapSection);\n'
         '\t\tentry = &this->mapSection->first;',
         '\tcase 0x11:\n'
          '\t\tthis->mapSection = (FileSection *)SectionData((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tthis->mapNextSection = SectionNext((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tentry = &this->mapSection->first;'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tthis->mapPending->textures[i] = g_textureSlots.ParseTexture((void *)entry->offset);\n'
         '\t\t\t} else {',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tthis->mapPending->textures[i] = g_textureSlots.ParseTexture((void *)SectionData(this->mapSection, entry));\n'
          '\t\t\t} else {'),
        ('\t\t\tthis->mapPending->textureCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->mapPending->textureCount++;\n'
          '\t\t\tentry = SectionNext(this->mapSection, entry);\n'
          '\t\t}'),
        ('\tcase 0x14:\n'
         '\t\tthis->mapSection = (FileSection *)this->mapNextSection->offset;\n'
         '\t\tthis->mapNextSection = (FileSectionEntry *)this->mapNextSection->next;\n'
         '\t\tRelocateSection(this->mapSection);\n'
         '\t\tthis->mapCurrentSection = this->mapSection;',
         '\tcase 0x14:\n'
          '\t\tthis->mapSection = (FileSection *)SectionData((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tthis->mapNextSection = SectionNext((FileSection *)this->mapFile, this->mapNextSection);\n'
          '\t\tthis->mapCurrentSection = this->mapSection;'),
        ('\t\t\tif (entry->size != 0) {\n'
         '\t\t\t\tvoid * nodes = (void *)(entry->offset + 0x10);\n'
         '\t\t\t\tRelocateModels((void *)entry->offset, nodes);\n'
         '\t\t\t\tthis->mapPending->models[i] = new Progress;',
         '\t\t\tif (entry->size != 0) {\n'
          '\t\t\t\tvoid * nodes = (void *)((BYTE *)SectionData(this->mapSection, entry) + 0x10);\n'
          '\t\t\t\tRelocateModels((void *)SectionData(this->mapSection, entry), nodes);\n'
          '\t\t\t\tthis->mapPending->models[i] = new Progress;'),
        ('\t\t\tthis->mapPending->modelCount++;\n'
         '\t\t\tentry = (FileSectionEntry *)entry->next;\n'
         '\t\t}',
         '\t\t\tthis->mapPending->modelCount++;\n'
          '\t\t\tentry = SectionNext(this->mapSection, entry);\n'
          '\t\t}'),
        ('void FileManager::freeStage_MAYBE1(char * path) {', 'void FileManager::freeStage_MAYBE1(size_t id) {'),
        ('p->stageId != (UINT)path', 'p->stageId != (UINT)id'),
        ('RelocateEntries(this->mapPending->sprites[i]);',
         'this->mapPending->sprites[i] = WideLoadMotion((const MotionDisc *)this->mapPending->sprites[i]);'),
        ('\t\t\t\tRelocateModels((void *)SectionData(this->mapSection, entry), nodes);\n'
         '\t\t\t\tthis->mapPending->models[i] = new Progress;',
         '\t\t\t\tModelNodes built((void *)SectionData(this->mapSection, entry), nodes);\n'
         '\t\t\t\tnodes = (void *)built.nodes;\n'
         '\t\t\t\tthis->mapPending->models[i] = new Progress;'),
        ('\t\tcase 0: return (void *)p->textures[z];',
         '\t\tcase 0: return (void *)(size_t)p->textures[z];'),
    ],
    "JSRF/Files/TitleFiles.cpp": [
        ('this->titleBinB = (void * __ptr32 *)operator new(this->titleBinBCount * 4);',
         'this->titleBinB = (void * __ptr32 *)operator new(this->titleBinBCount * sizeof(*this->titleBinB));'),
        ('this->titleBinA = (void * __ptr32 *)operator new(this->titleBinACount * 4);',
         'this->titleBinA = (void * __ptr32 *)operator new(this->titleBinACount * sizeof(*this->titleBinA));'),
        ('this->titleModels = (Progress * __ptr32 *)operator new(this->titleModelCount * 4);',
         'this->titleModels = (Progress * __ptr32 *)operator new(this->titleModelCount * sizeof(*this->titleModels));'),
        ('RelocateEntries(this->titleBinB[i]);',
         'this->titleBinB[i] = WideLoadMotion((const MotionDisc *)this->titleBinB[i]);'),
        ('\t\t\t\tRelocateModels((BYTE *)section + entry->offset, data);\n'
         '\t\t\t\tthis->titleModels[i] = new Progress;',
         '\t\t\t\tModelNodes built((BYTE *)section + entry->offset, data);\n'
         '\t\t\t\tdata = (BYTE *)built.nodes;\n'
         '\t\t\t\tthis->titleModels[i] = new Progress;'),
        ('\tthis->playdemo.entries = (EndingEntry *)(demo + 6);\n\tfor (UINT i = 0; i < this->playdemo.count; i++) {\n\t\tfor (UINT k = 0; k < 4; k++) {\n\t\t\tif (this->playdemo.entries[i].players[k] != NULL) {\n\t\t\t\tthis->playdemo.entries[i].players[k] = (EndingPlayer *)((BYTE *)this->playdemo.entries[i].players[k] + (UINT)demo);\n\t\t\t\tthis->playdemo.entries[i].players[k]->trailer = &this->playdemo.entries[i].players[k]->trailerStart;\n\t\t\t}\n\t\t}\n\t\tif (this->playdemo.entries[i].cameras != NULL) {\n\t\t\tthis->playdemo.entries[i].cameras = (EndingCamera *)((BYTE *)this->playdemo.entries[i].cameras + (UINT)demo);\n\t\t\tfor (UINT t = 0; t < this->playdemo.entries[i].cameraCount; t++) {\n\t\t\t\tif (this->playdemo.entries[i].cameras[t].keys != NULL) {\n\t\t\t\t\tthis->playdemo.entries[i].cameras[t].keys = (BYTE *)this->playdemo.entries[i].cameras[t].keys + (UINT)demo;\n\t\t\t\t\tRelocateCameraMotion(this->playdemo.entries[i].cameras[t].keys);\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n\n',
         '\tthis->playdemo.entries = WideLoadDemo((const DemoFileDisc *)demo);\n}\n\n'),
    ],
    "JSRF/Files/FileManagerEnemies.cpp": [
        ('record->extras_MAYBE = (void * __ptr32 *)operator new(count * 4);',
         'record->extras_MAYBE = (void * __ptr32 *)operator new(count * sizeof(*record->extras_MAYBE));'),
        ('record->modelData = (UINT * __ptr32 *)operator new(count << 2);',
         'record->modelData = (UINT * __ptr32 *)operator new(count * sizeof(*record->modelData));'),
        ('record->animations = (void * __ptr32 *)operator new(count << 2);',
         'record->animations = (void * __ptr32 *)operator new(count * sizeof(*record->animations));'),
        ('record->models = (Progress * __ptr32 *)operator new(count << 2);',
         'record->models = (Progress * __ptr32 *)operator new(count * sizeof(*record->models));'),
        ('(EnemyRecordFrame *)((BYTE *)&reader + id * 0x30 - 0x6F8)', '(EnemyRecordFrame *)((BYTE *)&this->enemyRecords[id] - offsetof(EnemyRecordFrame, record))'),
        ('#include "FileTypeReaders.hpp"', '#include "FileTypeReaders.hpp"\n#include "WideStage.hpp"'),
        ('g_collisionManager.RelocateTree((CollisionTreeNode *)record->extras_MAYBE[i], (int)record->extras_MAYBE[i]);',
         'record->extras_MAYBE[i] = (void *)LoadCollisionTree(record->extras_MAYBE[i], item->size);'),
        ('RelocateEntries(record->animations[k]);',
         'record->animations[k] = WideLoadMotion((const MotionDisc *)record->animations[k]);'),
        ('\t\t\t\t\tRelocateModels(section + item->offset, data);\n'
         '\t\t\t\t\tif ((this->enemyReader.modelFlags[i] & 8) != 0) {',
         '\t\t\t\t\tModelNodes built(section + item->offset, data);\n'
         '\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\tif ((this->enemyReader.modelFlags[i] & 8) != 0) {'),
    ],
    "JSRF/Files/FileManager.cpp": [
        ('this->missionDatReading->tableA = (MissionDatRecordHead * __ptr32 *)operator new(this->missionDatReading->count * 4);',
         'this->missionDatReading->tableA = (MissionDatRecordHead * __ptr32 *)operator new(this->missionDatReading->count * sizeof(*this->missionDatReading->tableA));'),
        ('memset(this->missionDatReading->tableA, 0, this->missionDatReading->count * 4);',
         'memset(this->missionDatReading->tableA, 0, this->missionDatReading->count * sizeof(*this->missionDatReading->tableA));'),
        ('this->missionDatReading->tableB = (BatchDrawRecord * __ptr32 *)operator new(this->missionDatReading->count * 4);',
         'this->missionDatReading->tableB = (BatchDrawRecord * __ptr32 *)operator new(this->missionDatReading->count * sizeof(*this->missionDatReading->tableB));'),
        ('memset(this->missionDatReading->tableB, 0, this->missionDatReading->count * 4);',
         'memset(this->missionDatReading->tableB, 0, this->missionDatReading->count * sizeof(*this->missionDatReading->tableB));'),
        ('*out = data;\n\t\t\t\tRelocateEntries(data);',
         '*out = WideLoadMotion((const MotionDisc *)data);'),
        ('RelocateCameraMotion(menu->cameraDat1);',
         'menu->cameraDat1 = WideLoadCamera((const CameraDisc *)menu->cameraDat1);'),
        ('RelocateEntries(data);\n\t\t\t\t\t\t\t\t*out = data;',
         '*out = WideLoadMotion((const MotionDisc *)data);'),
        ('RelocateCameraMotion(data);\n\t\t\t\t\t\t\t\t*out = data;',
         '*out = WideLoadCamera((const CameraDisc *)data);'),
        ('\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\tmenu->listProgress[i] = new Progress;',
         '\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\tdata = (FileSectionEntry *)built.nodes;\n'
         '\t\t\t\tmenu->listProgress[i] = new Progress;'),
        ('\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\tmenu->models[i] = new Progress;',
         '\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\tdata = (FileSectionEntry *)built.nodes;\n'
         '\t\t\t\tmenu->models[i] = new Progress;'),
        ('\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\tmenu->wallProgress[i] = new Progress;',
         '\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\tdata = (FileSectionEntry *)built.nodes;\n'
         '\t\t\t\tmenu->wallProgress[i] = new Progress;'),
        ('\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\tmenu->keyboard[i] = new Progress;',
         '\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\tdata = (FileSectionEntry *)built.nodes;\n'
         '\t\t\t\tmenu->keyboard[i] = new Progress;'),
        ('\t\t\t\tRelocateModels(section, data);\n'
         '\t\t\t\tmenu->font1Progress[i] = new Progress;',
         '\t\t\t\tModelNodes built(section, data);\n'
         '\t\t\t\tdata = (FileSectionEntry *)built.nodes;\n'
         '\t\t\t\tmenu->font1Progress[i] = new Progress;'),
        ('\t\t\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\t\t\tthis->miscFilesLoading->models[j] = new Progress;',
         '\t\t\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\t\tthis->miscFilesLoading->models[j] = new Progress;'),
        ('\t\t\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\t\t\tthis->miscFilesLoading->section5Models[j] = new CGizaProgress_MAYBE;',
         '\t\t\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\t\tthis->miscFilesLoading->section5Models[j] = new CGizaProgress_MAYBE;'),
        ('\t\t\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\t\t\tthis->miscFilesLoading->section7Skins[j] = new CSkinProgress;',
         '\t\t\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\t\tthis->miscFilesLoading->section7Skins[j] = new CSkinProgress;'),
        ('\t\t\t\t\t\tRelocateModels(mesh, &mesh->first);\n'
         '\t\t\t\t\t\tthis->missionDatReading->tableB[record->index] = new BatchDrawRecord;\n'
         '\t\t\t\t\t\tAppendBatchMesh(this->missionDatReading->tableB[record->index], record->index, g_pMGameGLInterface, g_drawFactory, (MeshDescription * __ptr32 *)&mesh->first);',
         '\t\t\t\t\t\tModelNodes built(mesh, &mesh->first);\n'
         '\t\t\t\t\t\tthis->missionDatReading->tableB[record->index] = new BatchDrawRecord;\n'
         '\t\t\t\t\t\tAppendBatchMesh(this->missionDatReading->tableB[record->index], record->index, g_pMGameGLInterface, g_drawFactory, (MeshDescription * __ptr32 *)&built.nodes->model);'),
        ('resolveMissionBinPtrs(this->pendingMissionBin->buf);',
         'this->pendingMissionBin->built = WideLoadMission(this->pendingMissionBin->buf);'),
        ('\t\tif (mission->id == id && y == 0) {\n\t\t\treturn mission->buf;',
         '\t\tif (mission->id == id && y == 0) {\n\t\t\treturn mission->built;'),
        ('\t\t\treturn (void *)misc->textureKeysFirst[z];',
         '\t\t\treturn (void *)(size_t)misc->textureKeysFirst[z];'),
    ],
    "JSRF/Files/EventFiles.cpp": [
        # an event's effect lists are two pointers each, 8 bytes on the Xbox and 16 here
        ('		info->effectFiles = (EventEffectList *)operator new(info->effectFileCnt * 8);\n		memset(info->effectFiles, 0, info->effectFileCnt * 8);',
         '		info->effectFiles = (EventEffectList *)operator new(info->effectFileCnt * sizeof(EventEffectList));\n		memset(info->effectFiles, 0, info->effectFileCnt * sizeof(EventEffectList));'),
        ('eventInfo->pathPoints = (void * __ptr32 *)operator new(eventInfo->pathCnt * 4);',
         'eventInfo->pathPoints = (void * __ptr32 *)operator new(eventInfo->pathCnt * sizeof(*eventInfo->pathPoints));'),
        ('eventInfo->pathValues = (void * __ptr32 *)operator new(eventInfo->pathCnt * 4);',
         'eventInfo->pathValues = (void * __ptr32 *)operator new(eventInfo->pathCnt * sizeof(*eventInfo->pathValues));'),
        ('eventInfo->curves = (void * __ptr32 *)operator new(eventInfo->pathCnt * 4);',
         'eventInfo->curves = (void * __ptr32 *)operator new(eventInfo->pathCnt * sizeof(*eventInfo->curves));'),
        ('memset(eventInfo->curves, 0, eventInfo->pathCnt * 4);',
         'memset(eventInfo->curves, 0, eventInfo->pathCnt * sizeof(*eventInfo->curves));'),
        ('eventInfo->resourceNames = (char * __ptr32 *)operator new(eventInfo->resourceFileCnt * 4);',
         'eventInfo->resourceNames = (char * __ptr32 *)operator new(eventInfo->resourceFileCnt * sizeof(*eventInfo->resourceNames));'),
        ('eventInfo->resourceHeaders = (void * __ptr32 *)operator new(eventInfo->resourceFileCnt * 4);',
         'eventInfo->resourceHeaders = (void * __ptr32 *)operator new(eventInfo->resourceFileCnt * sizeof(*eventInfo->resourceHeaders));'),
        ('eventInfo->kindNames = (char * __ptr32 *)operator new(eventInfo->kindCnt * 4);',
         'eventInfo->kindNames = (char * __ptr32 *)operator new(eventInfo->kindCnt * sizeof(*eventInfo->kindNames));'),
        ('eventInfo->sceneAnimationNames = (char * __ptr32 *)operator new(eventInfo->sceneAnimationCnt * 4);',
         'eventInfo->sceneAnimationNames = (char * __ptr32 *)operator new(eventInfo->sceneAnimationCnt * sizeof(*eventInfo->sceneAnimationNames));'),
        ('info->pageFrames[i] = (UINT * __ptr32 *)operator new(info->lineCounts[i] * 4);',
         'info->pageFrames[i] = (UINT * __ptr32 *)operator new(info->lineCounts[i] * sizeof(*info->pageFrames[i]));'),
        ('info->texts = (char * __ptr32 *)operator new(info->lineCounts[lang] * 4);',
         'info->texts = (char * __ptr32 *)operator new(info->lineCounts[lang] * sizeof(*info->texts));'),
        ('info->parts = (Progress * __ptr32 * __ptr32 *)operator new(info->kindCnt * 4);',
         'info->parts = (Progress * __ptr32 * __ptr32 *)operator new(info->kindCnt * sizeof(*info->parts));'),
        ('memset(info->parts, 0, info->kindCnt * 4);',
         'memset(info->parts, 0, info->kindCnt * sizeof(*info->parts));'),
        ('info->extraParts = (CSkinProgress * __ptr32 *)operator new(info->kindCnt * 4);',
         'info->extraParts = (CSkinProgress * __ptr32 *)operator new(info->kindCnt * sizeof(*info->extraParts));'),
        ('memset(info->extraParts, 0, info->kindCnt * 4);',
         'memset(info->extraParts, 0, info->kindCnt * sizeof(*info->extraParts));'),
        ('case 2: models = info->lookModels[2] = (Progress * __ptr32 *)operator new(info->lookModelCnts[kind] * 4); memset(info->clothModels, 0, info->clothCnt * 4); break;',
         'case 2: models = info->lookModels[2] = (Progress * __ptr32 *)operator new(info->lookModelCnts[kind] * sizeof(*info->lookModels[2])); memset(info->clothModels, 0, info->clothCnt * sizeof(*info->clothModels)); break;'),
        ('case 1: models = info->lookModels[1] = (Progress * __ptr32 *)operator new(info->lookModelCnts[kind] * 4); memset(info->clothModels, 0, info->clothCnt * 4); break;',
         'case 1: models = info->lookModels[1] = (Progress * __ptr32 *)operator new(info->lookModelCnts[kind] * sizeof(*info->lookModels[1])); memset(info->clothModels, 0, info->clothCnt * sizeof(*info->clothModels)); break;'),
        ('case 0: models = info->lookModels[0] = (Progress * __ptr32 *)operator new(info->lookModelCnts[kind] * 4); memset(info->clothModels, 0, info->clothCnt * 4); break;',
         'case 0: models = info->lookModels[0] = (Progress * __ptr32 *)operator new(info->lookModelCnts[kind] * sizeof(*info->lookModels[0])); memset(info->clothModels, 0, info->clothCnt * sizeof(*info->clothModels)); break;'),
        ('info->clothModels = (Progress * __ptr32 *)operator new(info->clothCnt * 4);\n\t\tmemset(info->clothModels, 0, info->clothCnt * 4);',
         'info->clothModels = (Progress * __ptr32 *)operator new(info->clothCnt * sizeof(*info->clothModels));\n\t\tmemset(info->clothModels, 0, info->clothCnt * sizeof(*info->clothModels));'),
        ('info->clothGrids = (CClothGrid_MAYBE * __ptr32 *)operator new(info->clothCnt * 4);\n\t\tmemset(info->clothModels, 0, info->clothCnt * 4);',
         'info->clothGrids = (CClothGrid_MAYBE * __ptr32 *)operator new(info->clothCnt * sizeof(*info->clothGrids));\n\t\tmemset(info->clothModels, 0, info->clothCnt * sizeof(*info->clothModels));'),
        ('if (info->kindCnt != 0) info->modelData = (UINT * __ptr32 *)operator new(info->kindCnt * 4);',
         'if (info->kindCnt != 0) info->modelData = (UINT * __ptr32 *)operator new(info->kindCnt * sizeof(*info->modelData));'),
        ('if (info->resourceFileCnt != 0) info->resources = (void * __ptr32 *)operator new((info->resourceFileCnt + info->extraResourceCnt_MAYBE) * 4);',
         'if (info->resourceFileCnt != 0) info->resources = (void * __ptr32 *)operator new((info->resourceFileCnt + info->extraResourceCnt_MAYBE) * sizeof(*info->resources));'),
        ('if (info->sceneAnimationCnt != 0) info->sceneAnimations = (void * __ptr32 *)operator new(info->sceneAnimationCnt * 4);',
         'if (info->sceneAnimationCnt != 0) info->sceneAnimations = (void * __ptr32 *)operator new(info->sceneAnimationCnt * sizeof(*info->sceneAnimations));'),
        ('memset(info->modelData, 0, info->kindCnt * 4);',
         'memset(info->modelData, 0, info->kindCnt * sizeof(*info->modelData));'),
        ('memset(info->resources, 0, info->resourceFileCnt * 4);',
         'memset(info->resources, 0, info->resourceFileCnt * sizeof(*info->resources));'),
        ('memset(info->sceneAnimations, 0, info->sceneAnimationCnt * 4);',
         'memset(info->sceneAnimations, 0, info->sceneAnimationCnt * sizeof(*info->sceneAnimations));'),
        ('#include "FileTypeReaders.hpp"', '#include "FileTypeReaders.hpp"\n#include "WideStage.hpp"'),
        ('operator delete(record->extras_MAYBE);',
         'FreeLoadedRecords(record->extras_MAYBE, record->extraCount_MAYBE);\n\t\toperator delete(record->extras_MAYBE);'),
        ('RelocateEntries(info->resources[i]);',
         'info->resources[i] = (BYTE *)WideLoadMotion((const MotionDisc *)info->resources[i]);'),
        ('RelocateCameraMotion(info->sceneAnimations[i]);',
         'info->sceneAnimations[i] = (BYTE *)WideLoadCamera((const CameraDisc *)info->sceneAnimations[i]);'),
        ('\t\t\t\tRelocateModels((BYTE *)(entry - 1), entry);\n'
         '\t\t\t\tinfo->partCount[i]++;',
         '\t\t\t\tModelNodes built((BYTE *)(entry - 1), entry);\n'
         '\t\t\t\tentry = (FileSectionEntry *)built.nodes;\n'
         '\t\t\t\tinfo->partCount[i]++;'),
        ('\t\t\t\tRelocateModels((BYTE *)(entry - 1), entry);\n'
         '\t\t\t\tinfo->extraParts[i] = new CSkinProgress;',
         '\t\t\t\tModelNodes built((BYTE *)(entry - 1), entry);\n'
         '\t\t\t\tentry = (FileSectionEntry *)built.nodes;\n'
         '\t\t\t\tinfo->extraParts[i] = new CSkinProgress;'),
        ('\t\t\tRelocateModels((BYTE *)(entry - 1), entry);\n'
         '\t\t\tmodels[i] = new Progress;',
         '\t\t\tModelNodes built((BYTE *)(entry - 1), entry);\n'
         '\t\t\tentry = (FileSectionEntry *)built.nodes;\n'
         '\t\t\tmodels[i] = new Progress;'),
        ('\t\t\tRelocateModels((BYTE *)(entry - 1), entry);\n'
         '\t\t\tinfo->clothModels[i] = new Progress;',
         '\t\t\tModelNodes built((BYTE *)(entry - 1), entry);\n'
         '\t\t\tentry = (FileSectionEntry *)built.nodes;\n'
         '\t\t\tinfo->clothModels[i] = new Progress;'),
        ('\t\tstrcpy(eventInfo->resourceNames[i], name);\n\t\tfilePos = (UINT *)((BYTE *)filePos + length);\n\t\tUINT rest = (UINT)filePos & 3;',
         '\t\tstrcpy(eventInfo->resourceNames[i], name);\n\t\tfilePos = (UINT *)((BYTE *)filePos + length);\n\t\tUINT rest = (UINT)((size_t)filePos & 3);'),
        ('\t\tUINT rest = (UINT)filePos & 3;',
         '\t\tUINT rest = (UINT)((size_t)filePos & 3);'),
    ],
    'JSRF/Input/PlayerRumble.cpp': [
        ('// Address: 0x000A1C50\n// Status: matching\nint CPlayer::StartTiredLoop() {\n\treturn playSound((UINT)this->playerSfxFileID, 15, &this->position);\n}', '// Address: 0x000A1C50\n// Status: matching\nint CPlayer::StartTiredLoop() {\n\treturn playSound(this->playerSfxFileID, 15, &this->position);\n}'),
        ('// Address: 0x000A1C70\n// Status: matching\nvoid CPlayer::StartLoopSound() {\n\tif (this->loopSound < 0) {\n\t\tthis->loopSound = playSound((UINT)this->playerSfxFileID, 0x17, &this->position);\n\t}\n}', '// Address: 0x000A1C70\n// Status: matching\nvoid CPlayer::StartLoopSound() {\n\tif (this->loopSound < 0) {\n\t\tthis->loopSound = playSound(this->playerSfxFileID, 0x17, &this->position);\n\t}\n}'),
    ],
    'JSRF/Effect/CLensFlare.hpp': [
        ('\tvoid *             layer1Texture;', '\tUINT               layer1Texture;'),
        ('\tvoid *             layer2Texture;', '\tUINT               layer2Texture;'),
    ],
    'JSRF/Player/CPlayer.hpp': [
        ('void  SetModelColour(struct ModelNode * node,', 'void  SetModelColour(struct ProgressMesh * node,'),
        ('\tvoid *    commonSfxFileID;', '\tUINT      commonSfxFileID;'),
        ('\tvoid *    playerSfxFileID;', '\tUINT      playerSfxFileID;'),
        # GetHead is Language::Get's body on the Xbox (JSRF/aliases.asm), which reads 4 bytes: the head is a whole
        # pointer here, and the pause map's soul markers crashed on the half of it (CPauseMap::DrawSoulMarkers)
        ("GraffitiSoulNode * GetHead(); // the body is Language::Get's, folded with it",
         "GraffitiSoulNode * GetHead() { return this->head; }   // its own body: Language::Get's (the alias) reads 4 bytes"),
    ],
    # the model files read through their Disc layouts, the nodes made as the game's records (WideFiles.cpp ModelNodes)
    'JSRF/Files/PeopleFiles.cpp': [
        ('\t\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\t\trec->models[j] = new Progress;',
         '\t\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\trec->models[j] = new Progress;'),
        ('RelocateEntries(rec->extras_MAYBE[j]);',
         'rec->extras_MAYBE[j] = WideLoadMotion((const MotionDisc *)rec->extras_MAYBE[j]);'),
        ('RelocateEntries(rec->animations[j]);',
         'rec->animations[j] = WideLoadMotion((const MotionDisc *)rec->animations[j]);'),
    ],
    'JSRF/Files/PlayerFileLoaders.cpp': [
        ('\t\t\t\t\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\t\t\t\t\tcharacter->models[j] = new CLayeredProgress_MAYBE;',
         '\t\t\t\t\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\t\t\t\tcharacter->models[j] = new CLayeredProgress_MAYBE;'),
        ('\t\t\t\t\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\t\t\t\t\t(&character->section3Model)[j] = new CGizaProgress_MAYBE;',
         '\t\t\t\t\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\t\t\t\t(&character->section3Model)[j] = new CGizaProgress_MAYBE;'),
        ('\t\t\t\t\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\t\t\t\t\t(&character->section5Model)[j] = new CSkinProgress;',
         '\t\t\t\t\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\t\t\t\t(&character->section5Model)[j] = new CSkinProgress;'),
        ('\t\t\t\t\t\t\t\tRelocateModels(sub, data);\n'
         '\t\t\t\t\t\t\t\tcharacter->section7Models[j] = new CLayeredProgress_MAYBE;',
         '\t\t\t\t\t\t\t\tModelNodes built(sub, data);\n'
         '\t\t\t\t\t\t\t\tdata = (void *)built.nodes;\n'
         '\t\t\t\t\t\t\t\tcharacter->section7Models[j] = new CLayeredProgress_MAYBE;'),
        ('RelocateEntries(data);\n\t\t\t\t\t\tanims->entries[j] = data;',
         'anims->entries[j] = WideLoadMotion((const MotionDisc *)data);'),
        ('RelocateCameraMotion(data);\n\t\t\t\t\t\tanims->motions[j] = data;',
         'anims->motions[j] = WideLoadCamera((const CameraDisc *)data);'),
        ('RelocateEntries(data);\n\t\t\t\t\t\tcharacter->binEntries[j] = data;',
         'character->binEntries[j] = WideLoadMotion((const MotionDisc *)data);'),
        ('RelocateCameraMotion(data);\n\t\t\t\t\t\tcharacter->binMotions[j] = data;',
         'character->binMotions[j] = WideLoadCamera((const CameraDisc *)data);'),
        # the offsets in the first and fourth sections' blocks are read where the player is made (WidePeople.cpp)
        ('\t\t\t\t\tPlayerAnimsBlock * block = anims->block;\n'
         '\t\t\t\t\tif (block->dataOffset_MAYBE != 0) {\n'
         '\t\t\t\t\t\tblock->dataOffset_MAYBE += (UINT)block;\n'
         '\t\t\t\t\t}\n', ''),
        ('\t\t\t\t\tPlayerAnimsBlock * block = (PlayerAnimsBlock *)character->binBlock;\n'
         '\t\t\t\t\tif (block->dataOffset_MAYBE != 0) {\n'
         '\t\t\t\t\t\tblock->dataOffset_MAYBE += (UINT)block;\n'
         '\t\t\t\t\t}\n', ''),
        ('\t\t\t\t\tPlayerAnimsTable * table = anims->table;\n'
         '\t\t\t\t\tif (table->count != 0) {\n'
         '\t\t\t\t\t\tfor (UINT k = 0; k < table->count; k++) {\n'
         '\t\t\t\t\t\t\tif (table->entries[k].offset != 0) {\n'
         '\t\t\t\t\t\t\t\ttable->entries[k].offset += (UINT)table;\n'
         '\t\t\t\t\t\t\t}\n'
         '\t\t\t\t\t\t}\n'
         '\t\t\t\t\t}\n', ''),
        ('\t\t\t\t\tPlayerAnimsTable * table = (PlayerAnimsTable *)character->binTable;\n'
         '\t\t\t\t\tif (table->count != 0) {\n'
         '\t\t\t\t\t\tfor (UINT k = 0; k < table->count; k++) {\n'
         '\t\t\t\t\t\t\tif (table->entries[k].offset != 0) {\n'
         '\t\t\t\t\t\t\t\ttable->entries[k].offset += (UINT)table;\n'
         '\t\t\t\t\t\t\t}\n'
         '\t\t\t\t\t\t}\n'
         '\t\t\t\t\t}\n', ''),
        ('\t\treturn (void *)(&ch->textureKey)[z];',
         '\t\treturn (void *)(size_t)(&ch->textureKey)[z];'),
        ('\t\treturn (void *)ch->pvFileId;',
         '\t\treturn (void *)(size_t)ch->pvFileId;'),
    ],
    'JSRF/Files/ProgressFileLoaders.cpp': [
        ('\t\t\t\tRelocateModels(file + entry->offset, data);\n'
         '\t\t\t\tthis->progressObjects[i] = new Progress;',
         '\t\t\t\tModelNodes built(file + entry->offset, data);\n'
         '\t\t\t\tdata = (FileSectionEntry *)built.nodes;\n'
         '\t\t\t\tthis->progressObjects[i] = new Progress;'),
        ('this->progressTable = operator new(size);\n\t\t\t\tmemcpy(this->progressTable, file + entry->offset, size);\n\t\t\t\tRelocateEntries(this->progressTable);',
         'this->progressTable = WideLoadMotionCopy(file + entry->offset, size);'),
    ],
    'JSRF/Files/StageBin.cpp': [
        ('\t\t\t\t\t\t\tRelocateModels(data, data + 0x10);\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k] = new Progress;\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k]->flags &= ~2;\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k]->flags &= ~8;\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k]->flags |= 8;\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)(data + 0x10));',
         '\t\t\t\t\t\t\tModelNodes built(data, data + 0x10);\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k] = new Progress;\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k]->flags &= ~2;\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k]->flags &= ~8;\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k]->flags |= 8;\n'
         '\t\t\t\t\t\t\tthis->progresses[n][k]->Create(g_pMGameGLInterface, g_drawFactory, built.nodes);'),
        ('\t\t\tRelocateModels(header, node);\n'
         '\t\t\tif (node->textures != NULL) {',
         '\t\t\tModelNodes built(header, node);\n'
         '\t\t\tnode = (ProgressNode *)built.nodes;\n'
         '\t\t\tif (node->textures != NULL) {'),
        ('RelocateEntries(data);\n\t\t\t\t\tthis->textureAnims[i][k] = (short *)data;',
         'this->textureAnims[i][k] = (short *)WideLoadMotion((const MotionDisc *)data);'),
        (
         '\tthis->collisions = (StageCollisions *)((BYTE *)stgBinBuf + this->fileBuf->collisions);\n'
         '\tif (this->collisions->sets.o != 0) {\n'
         '\t\tthis->collisions->sets.o += (UINT)this->collisions;\n'
         '\t\tfor (i = 0; i < this->collisions->count; i++) {\n'
         '\t\t\tUINT groups = ((CollisionSet *)this->collisions->sets.p)[i].groups.o;\n'
         '\t\t\tif (groups != 0) {\n'
         '\t\t\t\t((CollisionSet *)this->collisions->sets.p)[i].groups.p = (BYTE *)this->collisions + groups;\n'
         '\t\t\t\tfor (UINT j = 0; j < ((CollisionSet *)this->collisions->sets.p)[i].groupCount; j++) {\n'
         '\t\t\t\t\tUINT offset = ((CollisionGroup *)((CollisionSet *)this->collisions->sets.p)[i].groups.p)[j].vertices.o;\n'
         '\t\t\t\t\tif (offset != 0) {\n'
         '\t\t\t\t\t\tCollisionGroup * groupList = (CollisionGroup *)((CollisionSet *)this->collisions->sets.p)[i].groups.p;\n'
         '\t\t\t\t\t\tgroupList[j].vertices.p = (BYTE *)this->collisions + offset;\n'
         '\t\t\t\t\t}\n'
         '\t\t\t\t\toffset = ((CollisionGroup *)((CollisionSet *)this->collisions->sets.p)[i].groups.p)[j].edges.o;\n'
         '\t\t\t\t\tif (offset != 0) {\n'
         '\t\t\t\t\t\t((CollisionGroup *)((CollisionSet *)this->collisions->sets.p)[i].groups.p)[j].edges.p = (BYTE *)this->collisions + offset;\n'
         '\t\t\t\t\t}\n'
         '\t\t\t\t}\n'
         '\t\t\t}\n'
         '\t\t}\n'
         '\t}\n'
         '\tthis->fileRails = (StageRails *)((BYTE *)stgBinBuf + this->fileBuf->rails);\n'
         '\tthis->fileRails->lists.o += (UINT)this->fileRails;\n'
         '\tfor (i = 0; i < 0x400; i++) {\n'
         '\t\tUINT offset = ((RailList *)this->fileRails->lists.p)[i].items.o;\n'
         '\t\tif (offset != 0) {\n'
         '\t\t\t((RailList *)this->fileRails->lists.p)[i].items.p = (BYTE *)this->fileRails + offset;\n'
         '\t\t\tOffPtr * items = (OffPtr *)((RailList *)this->fileRails->lists.p)[i].items.p;\n'
         '\t\t\tfor (UINT j = 0; j < ((RailList *)this->fileRails->lists.p)[i].count; j++) {\n'
         '\t\t\t\titems[j].o += (UINT)this->fileRails;\n'
         '\t\t\t\tOffPtr * item = (OffPtr *)items[j].p;\n'
         '\t\t\t\tif (item->o < this->fileBuf->railOffsetLimit) {\n'
         '\t\t\t\t\tRELOCATE(item, this->fileRails);\n'
         '\t\t\t\t}\n'
         '\t\t\t}\n'
         '\t\t}\n'
         '\t}\n'
         '\tthis->fileVisuals = (StageVisuals *)((BYTE *)stgBinBuf + this->fileBuf->visuals);\n'
         '\tthis->fileVisuals->groups.o += (UINT)this->fileVisuals;\n'
         '\tthis->fileVisuals->regions.o += (UINT)this->fileVisuals;\n'
         '\tfor (i = 0; i < this->fileVisuals->count; i++) {\n'
         '\t\t((StageObjectGroup *)this->fileVisuals->groups.p)[i].objects.o += (UINT)this->fileVisuals;\n'
         '\t\tREGIONS(this->fileVisuals)[i].subs.o += (UINT)this->fileVisuals;\n'
         '\t\tREGIONS(this->fileVisuals)[i].visible.o += (UINT)this->fileVisuals;\n'
         '\t\tREGIONS(this->fileVisuals)[i].directionZones.o += (UINT)this->fileVisuals;\n'
         '\t\tREGIONS(this->fileVisuals)[i].colourZones.o += (UINT)this->fileVisuals;\n'
         '\t\tREGIONS(this->fileVisuals)[i].colourZones2.o += (UINT)this->fileVisuals;\n'
         '\t\tREGIONS(this->fileVisuals)[i].lightZones.o += (UINT)this->fileVisuals;\n'
         '\t}\n',
         '\tthis->built = new StageBuilt(stgBinBuf);\n'
         '\tthis->collisions = this->built->collisions;\n'
         '\tthis->fileRails = &this->built->railLists;\n'
         '\tthis->fileVisuals = this->built->visuals;\n'),
        ('\tif (this->modelSets != NULL) {\n\t\toperator delete(this->modelSets);\n\t}\n}\n',
         '\tif (this->modelSets != NULL) {\n\t\toperator delete(this->modelSets);\n\t}\n\tdelete this->built;\n}\n'),
        ('// Turns an offset from base into a pointer\n#define RELOCATE(field, base) ((field)->p = (BYTE *)(base) + (field)->o)\n',
         ''),
    ],
    # the file formats read through their Disc layouts (JSRF/Files/WideFiles.hpp)
    'JSRF/Core/CTextureSlots.cpp': [
        ('// A texture record of the files: the key, then the description, then the data\nstruct TextureRecord {\n\tUINT        key;\n\tDWORD       reserved_MAYBE[3];\n\tTextureDesc desc;   // 0x10\n};\n',
         '#include "../Files/WideFiles.hpp"   // TextureRecordDisc: the texture record as the file has it\n'),
        ('\tTextureRecord * record = (TextureRecord *)texData;\n',
         '\tconst TextureRecordDisc * record = (const TextureRecordDisc *)texData;\n'),
        ('\tTextureDesc * header = &record->desc;\n', ''),
        ('\t\tTextureDesc desc = *header;\n\t\tdesc.data = header + 1;\n',
         '\t\tTextureDesc desc;\n\t\tdesc.data = (BYTE *)record + sizeof(TextureRecordDisc);\n\t\tdesc.width = record->width;\n\t\tdesc.height = record->height;\n\t\tdesc.flags = record->flags;\n\t\tdesc.levels = record->levels;\n'),
        ('UINT CTextureSlots::LoadFixedKeyTexture(int index, UINT texture) {',
         'UINT CTextureSlots::LoadFixedKeyTexture(int index, void * texture) {'),
        ('\tdesc.data = (void *)texture;\n', '\tdesc.data = texture;\n'),
        ('DWORD CTextureSlots::ParseTextureList(void * records) {',
         'UINT * CTextureSlots::ParseTextureList(void * records) {'),
        ('\treturn (DWORD)block;\n', '\treturn block;\n'),
        ('void CTextureSlots::ReleaseTextureList(DWORD handle) {\n\tUINT * block = (UINT *)handle;\n',
         'void CTextureSlots::ReleaseTextureList(UINT * handle) {\n\tUINT * block = handle;\n'),
    ],
    'JSRF/Core/CTextureSlots.hpp': [
        ('UINT LoadFixedKeyTexture(int index, UINT texture);', 'UINT LoadFixedKeyTexture(int index, void * texture);'),
        ('DWORD ParseTextureList(void * records);', 'UINT * ParseTextureList(void * records);'),
        ('void ReleaseTextureList(DWORD handle);', 'void ReleaseTextureList(UINT * handle);'),
    ],
    'JSRF/Files/MarkDefaultFiles.cpp': [
        ('LoadFixedKeyTexture(0, (int)this->markDefaultFile)', 'LoadFixedKeyTexture(0, this->markDefaultFile)'),
        ('LoadFixedKeyTexture(1, (int)this->markDefaultFile)', 'LoadFixedKeyTexture(1, this->markDefaultFile)'),
    ],
    'JSRF/Mission/RacePathManager.hpp': [
        ('\tStageModelList * list;\n\tDWORD                handle;\n', '\tStageModelList * list;\n\tUINT *               handle;   // the keys of ParseTextureList\n'),
        ('void __stdcall RelocateModels(void * table, void * models);\n',
         'void __stdcall RelocateModels(void * table, void * models);\n'
         '#include "../Files/WideFiles.hpp"   // ModelNodes: the nodes of a model file as the game\'s own records\n'),
        ('void __stdcall RelocateEntries(void * file);',
         'void __stdcall RelocateEntries(void * file);\n#include "../Files/WideFiles.hpp"'),
        ('// Collision data (StageBin::collisions)\n'
         'struct CollisionGroup {\n'
         '\tBYTE   pad_0x00[0x58];\n'
         '\tOffPtr vertices; // 0x58\n'
         '\tDWORD  unused_0x5C;\n'
         '\tOffPtr edges;    // 0x60\n'
         '\tBYTE   pad_0x64[0x0C];\n'
         '};\n'
         'struct CollisionSet {\n'
         '\tBYTE   pad_0x00[0x18];\n'
         '\tOffPtr groups;     // 0x18, CollisionGroup[]\n'
         '\tUINT   groupCount; // 0x1C\n'
         '};\n'
         'struct StageCollisions {\n'
         '\tOffPtr sets;  // CollisionSet[]\n'
         '\tUINT   count;\n'
         '};\n'
         '\n'
         '// Rails (StageBin::fileRails): 0x400 lists of offsets to items\n'
         'struct RailList {\n'
         '\tOffPtr items; // OffPtr[]\n'
         '\tUINT   count;\n'
         '};\n'
         'struct StageRails {\n'
         '\tOffPtr lists; // RailList[0x400]\n'
         '};\n',
         '// The stage file is read through its own layout (WideFiles.hpp) and StageBuilt makes the game\'s records of it:\n'
         '// the collisions are a Collisions and the rails the GrindPathGroup of every cell (CSysColiManager.hpp), the visuals\n'
         '// the structures below. A pointer to an array of plain numbers of the file is a StagePointer.\n'
         'struct Collisions;\n'
         'struct GrindPathGroup;\n'
         'struct StagePointer {\n'
         '\tvoid * p;\n'
         '};\n'),
        ('\tOffPtr objects; // StageObject[]\n', '\tStagePointer objects; // StageObject[]\n'),
        ('\tOffPtr    subs;           // 0x90, 0x90 bytes each\n', '\tStagePointer subs;        // 0x90, 0x90 bytes each\n'),
        ('\tOffPtr    visible;        // 0x98, UINT[]: regions visible from here\n', '\tStagePointer visible;     // 0x98, UINT[]: regions visible from here\n'),
        ('\tOffPtr    directionZones; // 0xF0, DirectionZone[]\n', '\tStagePointer directionZones; // 0xF0, DirectionZone[]\n'),
        ('\tOffPtr    colourZones;    // 0xF8, ColourZone[]\n', '\tStagePointer colourZones; // 0xF8, ColourZone[]\n'),
        ('\tOffPtr    colourZones2;   // 0x100, ColourZone[]\n', '\tStagePointer colourZones2; // 0x100, ColourZone[]\n'),
        ('\tOffPtr    lightZones;     // 0x108, LightZone[]\n', '\tStagePointer lightZones;  // 0x108, LightZone[]\n'),
        ('\tOffPtr groups;  // StageObjectGroup[count]\n\tOffPtr regions; // StageVisual[count]\n',
         '\tStagePointer groups;  // StageObjectGroup[count]\n\tStagePointer regions; // StageVisual[count]\n'),
        ('\tStageCollisions * collisions;   // 0x08\n', '\tCollisions *      collisions;   // 0x08, StageBuilt::collisions\n'),
        ('\tStageRails *      fileRails;    // 0x0C\n', '\tGrindPathGroup * * fileRails;   // 0x0C, the address of StageBuilt::railLists\n'),
        ('\tStageBinFile *    fileBuf;           // 0xC48\n',
         '\tStageBinFile *    fileBuf;           // 0xC48\n\tstruct StageBuilt * built;           // the records made of the file\'s (WideFiles.hpp)\n'),
        ('\tStageCollisions * GetCollisions() { return this->collisions; }', '\tCollisions * GetCollisions() { return this->collisions; }'),
        ('\tStageRails * GetRails() { return this->fileRails; }', '\tGrindPathGroup * __ptr32 * GetRails() { return this->fileRails; }'),
    ],
    'JSRF/Effect/EffectModels.cpp': [
        ('#include "EffectView.hpp"\n', '#include "EffectView.hpp"\n#include "../Files/WideFiles.hpp"   // EFFECT_FILE_STRIDE, EFFECT_FILE_DATA\n'),
        ('\t\tmemcpy(record, p, sizeof(EffectRecord));\n\t\tp = (DWORD *)((BYTE *)p + sizeof(EffectRecord));\n',
         '\t\tmemcpy(record, p, EFFECT_FILE_DATA);\n\t\tmemset((BYTE *)record + EFFECT_FILE_DATA, 0, sizeof(EffectRecord) - EFFECT_FILE_DATA);\n\t\tp = (DWORD *)((BYTE *)p + EFFECT_FILE_STRIDE);\n'),
        ('\t\tRelocateModels(entry - 1, entry);\n'
         '\t\tfor (EffectRecord * p = records; p != NULL; p = p->next) {',
         '\t\tModelNodes built(entry - 1, entry);\n'
         '\t\tentry = (FileSectionEntry *)built.nodes;\n'
         '\t\tfor (EffectRecord * p = records; p != NULL; p = p->next) {'),
    ],
    'JSRF/Effect/EffectView.hpp': [
        ('\tEffectRecord * next;\n};\n',
         '\tEffectRecord * next;\n};\nstatic_assert(offsetof(EffectRecord, texture) == 0x658, "EffectRecord: the run-time slots of ptcl*.dat start at 0x658");\n'),
        ('\tDWORD params[2];\n',
         '\tstruct { DWORD word; void * list; } params;   // list: g_effectListHead_MAYBE, in every entry of the table; nothing reads either\n'),
    ],
    'JSRF/Files/FileTypeReaders.hpp': [
        ('\tEventEffect * next; // 0x668\n};\n',
         '\tEventEffect * next; // 0x668\n};\nstatic_assert(offsetof(EventEffect, textureKey) == 0x658, "EventEffect: the run-time slots of ptcl*.dat start at 0x658");\n'),
        ('// The preset of a player of the ending (a SomePerPlayerObjMember of playdemo01.dat,\n// handed to the mission through globals 0x14D to 0x150, followed by bytes of its own\n// that its +0x2C points to)\nstruct EndingPlayer {\n\tBYTE   pad_0x00[0x2C];\n\tvoid * trailer;       // 0x2C, set to &trailerStart\n\tBYTE   pad_0x30[4];\n\tBYTE   trailerStart;  // 0x34\n};\n// A camera of an entry (0x30 bytes, the layout of DemoCamEntry)\nstruct EndingCamera {\n\tBYTE   pad_0x00[0xC];\n\tvoid * keys;      // 0x0C, an offset, then a pointer, relocated by RelocateCameraMotion\n\tBYTE   pad_0x10[0x30 - 0x10];\n};\n// An entry of playdemo01.dat (0x1C bytes, DemoEntry); the pointers are offsets from\n// the start of the file until KeepPlayDemo relocates them\nstruct EndingEntry {\n\tUINT                frames;       // 0x00, how long the entry plays\n\tEndingPlayer *    players[4];   // 0x04\n\tEndingCamera * cameras;      // 0x14\n\tUINT                cameraCount;  // 0x18\n};\n// The start of playdemo01.dat (DemoFile)\nstruct EndingFile {\n\tUINT   count;\n\tDWORD  chapterAndMission;         // 0x04, mission digits 3-4 in the low byte, the chapter in the next\n\tint    charIds[4];                // 0x08, character id + 1 of players 1-4\n\tEndingEntry entries[1];       // 0x18\n};\n\n',
         '// The demo file as the game has it in memory is DemoEntry (WideDemo.hpp)\n#include "WideDemo.hpp"\n\n'),
    ],
    'MUSASHI/DeviceSetup.cpp': [
        ('void * window = (void *)this->window;', 'void * window = this->window;'),
    ],
    'MUSASHI/MGLCLASS.hpp': [
        ('DWORD window;', 'HWND__ * window;'),
    ],
    'JSRF/CMusashi.hpp': [
        ('UINT           window; ', 'HWND__ *       window; '),
        ('int Init(UINT * instance, UINT window);', 'int Init(UINT * instance, HWND window);'),
    ],
    'JSRF/Sound/SoundBankPlay.cpp': [
        ('descs[0].headFormat_MAYBE = (DWORD)&g_pcmStereo22050_16;', 'descs[0].headFormat_MAYBE = (void *)&g_pcmStereo22050_16;'),
        ('desc->soundFormat_MAYBE = (DWORD)wav->formats[j];', 'desc->soundFormat_MAYBE = wav->formats[j];'),
        ('} list = { 0xC, total + 1, descs };', '} list = { sizeof(list), total + 1, descs };'),
    ],
    'MUSASHI/RiffReader.cpp': [
        ('OpenStream(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, IFileStream * * out, DWORD f);', 'OpenStream(DWORD a, const char * b, const char * c, DWORD d, DWORD e, IFileStream * * out, DWORD f);'),
        ('CRiffFile::Open(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) {', 'CRiffFile::Open(DWORD a, size_t b, size_t c, DWORD d, DWORD e) {'),
        ('CWave::OpenWave(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) {', 'CWave::OpenWave(DWORD a, size_t b, size_t c, DWORD d, DWORD e) {'),
        ('const char * c, DWORD d, DWORD e, IFileStream * * out, DWORD f);', 'const char * c, DWORD d, DWORD e, IFileStream * * out, IUnknown * f);'),
        ('OpenStream(a, b, c, d, e, &this->stream, 0);', 'OpenStream(a, (const char *)b, (const char *)c, d, e, &this->stream, 0);'),
    ],
    'MUSASHI/LibraryFactory.cpp': [
        ('OpenWave(DWORD a, void * b, void * c, DWORD d, DWORD e, WaveStream * * out,', 'OpenWave(DWORD a, size_t b, size_t c, DWORD d, DWORD e, WaveStream * * out,'),
        ('->OpenWave(a, (DWORD)b, (DWORD)c, d, e);', '->OpenWave(a, b, c, d, e);'),
    ],
    'MUSASHI/CStreamSound.cpp': [
        ('this->bufferDesc.dwFlags = this->description.bufferOrFlags_MAYBE;', 'this->bufferDesc.dwFlags = (DWORD)(size_t)this->description.bufferOrFlags_MAYBE;'),
        ('OpenWave(0, &block->source, &block->secondName_MAYBE, 0, 0xC, &block->stream, 0)', 'OpenWave(0, (size_t)&block->source, (size_t)&block->secondName_MAYBE, 0, 0xC, &block->stream, 0)'),
        ('OpenWave(block->source, (void *)block->sourceStart_MAYBE, (void *)block->sourceEnd_MAYBE, block->sourceFlags_MAYBE, 1,', 'OpenWave((DWORD)(size_t)block->source, (size_t)block->sourceStart_MAYBE, (size_t)block->sourceEnd_MAYBE, block->sourceFlags_MAYBE, 1,'),
        ('OpenWave(0, NULL, (void *)block->source, block->sourceStart_MAYBE, 2,', 'OpenWave(0, 0, (size_t)block->source, (DWORD)(size_t)block->sourceStart_MAYBE, 2,'),
    ],
    'MUSASHI/SoundBufferPlayback.cpp': [
        ('this->bufferDesc.lpwfxFormat = format;\n\t\t\t\tif ((this->creation.flags & 2) != 0) {\n\t\t\t\t\tthis->bufferDesc.dwFlags = this->creation.bufferOrFlags_MAYBE;', 'this->bufferDesc.lpwfxFormat = format;\n\t\t\t\tif ((this->creation.flags & 2) != 0) {\n\t\t\t\t\tthis->bufferDesc.dwFlags = (DWORD)(size_t)this->creation.bufferOrFlags_MAYBE;'),
        ('format;\n\t\t\t\t\tif ((this->creation.flags & 2) != 0) {\n\t\t\t\t\t\tthis->bufferDesc.dwFlags = this->creation.bufferOrFlags_MAYBE;', 'format;\n\t\t\t\t\tif ((this->creation.flags & 2) != 0) {\n\t\t\t\t\t\tthis->bufferDesc.dwFlags = (DWORD)(size_t)this->creation.bufferOrFlags_MAYBE;'),
        ('first->format;\n\t\t\tif ((this->creation.flags & 2) != 0) {\n\t\t\t\tthis->bufferDesc.dwFlags = this->creation.bufferOrFlags_MAYBE;', 'first->format;\n\t\t\tif ((this->creation.flags & 2) != 0) {\n\t\t\t\tthis->bufferDesc.dwFlags = (DWORD)(size_t)this->creation.bufferOrFlags_MAYBE;'),
        ('(this->creation.bufferOrFlags_MAYBE & 1) != 0) {\n\t\thr = S_OK;\n\t\tthis->bufferDesc.dwFlags = this->creation.bufferOrFlags_MAYBE;', '((size_t)this->creation.bufferOrFlags_MAYBE & 1) != 0) {\n\t\thr = S_OK;\n\t\tthis->bufferDesc.dwFlags = (DWORD)(size_t)this->creation.bufferOrFlags_MAYBE;'),
        ('this->bufferDesc.dwSize = sizeof(DSBUFFERDESC);\n\t\tif ((this->creation.flags & 2) != 0) {\n\t\t\tthis->bufferDesc.dwFlags = this->creation.bufferOrFlags_MAYBE;', 'this->bufferDesc.dwSize = sizeof(DSBUFFERDESC);\n\t\tif ((this->creation.flags & 2) != 0) {\n\t\t\tthis->bufferDesc.dwFlags = (DWORD)(size_t)this->creation.bufferOrFlags_MAYBE;'),
        ('OpenWave(0, &block->source, &block->secondName_MAYBE, 0, 4, &block->stream, 0)', 'OpenWave(0, (size_t)&block->source, (size_t)&block->secondName_MAYBE, 0, 4, &block->stream, 0)'),
        ('OpenWave(block->source, (void *)block->sourceStart_MAYBE, (void *)block->sourceEnd_MAYBE, block->sourceFlags_MAYBE, 1,', 'OpenWave((DWORD)(size_t)block->source, (size_t)block->sourceStart_MAYBE, (size_t)block->sourceEnd_MAYBE, block->sourceFlags_MAYBE, 1,'),
        ('OpenWave(0, NULL, (void *)block->source, block->sourceStart_MAYBE, 2,', 'OpenWave(0, 0, (size_t)block->source, (DWORD)(size_t)block->sourceStart_MAYBE, 2,'),
    ],
    'MUSASHI/SoundCreationEntry.hpp': [
        ('DWORD headFormat_MAYBE;', 'void * headFormat_MAYBE;'),
        ('DWORD name_MAYBE;', 'void * name_MAYBE;'),
        ('DWORD soundFormat_MAYBE;', 'void * soundFormat_MAYBE;'),
    ],
    'MUSASHI/CSoundBuffer.hpp': [
        ('\t\t};\n\t};\n\tBYTE           pad_0x20[0xF4];', '\t\t};\n\t\tchar           name_0x10[0x104];   // the name of the creation record, which the record shares\n\t};'),
        ('DWORD          bufferOrFlags_MAYBE;', 'void *         bufferOrFlags_MAYBE;'),
        ('DWORD          source;          // 0x010', 'void *         source;          // 0x010'),
        ('DWORD          sourceStart_MAYBE;', 'void *         sourceStart_MAYBE;'),
        ('DWORD          sourceEnd_MAYBE;', 'void *         sourceEnd_MAYBE;'),
        ('OpenWave(DWORD a, void * b, void * c, DWORD d,', 'OpenWave(DWORD a, size_t b, size_t c, DWORD d,'),
    ],
    # words that are a pointer for one selector and a number for another: size_t as parameter, return value or local
    'MUSASHI/DeviceCaps.cpp': [
        ('DWORD __stdcall CBufferBase::GetBufferProperty(UINT query) {', 'size_t __stdcall CBufferBase::GetBufferProperty(UINT query) {'),
        ('return (DWORD)this->vertexBuffer;', 'return (size_t)this->vertexBuffer;'),
        ('return (DWORD)this->indexBuffer;', 'return (size_t)this->indexBuffer;'),
    ],
    'MUSASHI/CVertexBuffer.hpp': [
        ('virtual DWORD   __stdcall GetBufferProperty(UINT query);', 'virtual size_t  __stdcall GetBufferProperty(UINT query);'),
    ],
    'MUSASHI/DeviceLights.cpp': [
        ('CDeviceLights::SetLightProperty(UINT index, UINT what, DWORD data) {', 'CDeviceLights::SetLightProperty(UINT index, UINT what, size_t data) {'),
    ],
    'MUSASHI/CVertexShader.hpp': [
        ('DWORD                    declaration;', 'void *                   declaration;'),
        ('HRESULT LoadShader(DWORD declaration, DWORD * function, DWORD mode);', 'HRESULT LoadShader(size_t declaration, DWORD * function, DWORD mode);'),
    ],
    'JSRF/Musashi.cpp': [
        ('g_inputManager->FindDevice((void *)4, (BYTE)connectedIndex, &device)', 'g_inputManager->FindDevice(4, (BYTE)connectedIndex, &device)'),
        ('int CMusashi::Init(UINT * instance, UINT window) {', 'int CMusashi::Init(UINT * instance, HWND window) {'),
        ('CreateInputManager((UINT)this->instance, this->window,',
         'CreateInputManager(this->instance, this->window,'),
    ],
    'MUSASHI/ControllerItemTypes.hpp': [
        ('DWORD key;           // the first argument of slot 6 of the device source', 'void * key;          // the first argument of slot 6 of the device source: a name, a product id or a type number'),
    ],
    'JSRF/Graffiti/GraffitiTagSave.cpp': [
        ('g_pMGameGLInterface->LoadTexture((UINT)out, &desc);', 'g_pMGameGLInterface->LoadTexture((size_t)out, &desc);'),
    ],
    'JSRF/Files/MotionFile.cpp': [
        ('\tvoid * block = operator new(size + 0x14);\n\tif (block != NULL) {\n\t\tvoid * aligned = (void *)(((DWORD)block + 0x13) & ~0xF);\n\t\t((void **)aligned)[-1] = block;\n\t\tresult = aligned;',
         '\tvoid * block = operator new(size + 0x10 + sizeof(void *));\n\tif (block != NULL) {\n\t\tvoid * aligned = (void *)(((size_t)block + sizeof(void *) + 0xF) & ~(size_t)0xF);\n\t\tmemcpy((char *)aligned - sizeof(void *), &block, sizeof(void *));\n\t\tresult = aligned;'),
        ('\toperator delete(((void **)block)[-1]);', '\tvoid * original;\n\tmemcpy(&original, (char *)block - sizeof(void *), sizeof(void *));\n\toperator delete(original);'),
        ('void __stdcall RelocateModels(void * table, void * models) {',
         '#if 0   // the old relocation: the 64-bit build builds the file with ModelNodes (WideFiles.cpp)\nvoid __stdcall RelocateModels(void * table, void * models) {'),
        ('}\n\n// Address: 0x0006EA40',
         '}\n#endif\n\n// Address: 0x0006EA40'),
        ('void __stdcall RelocateEntries(void * data) {',
         '#if 0   // the old relocation: the 64-bit build uses WideLoadMotion\nvoid __stdcall RelocateEntries(void * data) {'),
        ('}\n\n// Address: 0x0006EA90',
         '}\n#endif\n\n// Address: 0x0006EA90'),
        ('void __stdcall RelocateCameraMotion(void * data) {',
         '#if 0   // the old relocation: the 64-bit build uses WideLoadMotion\nvoid __stdcall RelocateCameraMotion(void * data) {'),
        ('}\n\n// Address: 0x0006EBB0',
         '}\n#endif\n\n// Address: 0x0006EBB0'),
    ],
    'JSRF/Musashi.hpp': [
        ('typedef char ParticleParams_size_check[sizeof(ParticleParams) == 0x66C ? 1 : -1];\n',
         'typedef char ParticleParams_size_check[sizeof(ParticleParams) == 0x66C ? 1 : -1];\nstatic_assert(offsetof(ParticleParams, textureKey) == 0x658, "ParticleParams: the run-time slots of ptcl*.dat start at 0x658");\n'),
        ('CreateSoundSystem(DWORD window, IUnknown', 'CreateSoundSystem(HWND window, IUnknown'),
    ],
    'MUSASHI/CDrawBuffer.cpp': [
        ('(((DWORD)this + 0x13) & 0xFFFFFFF0)', '(((size_t)this + 0x13) & ~(size_t)0xF)'),
        ('(((DWORD)this->stateStorage + 15) & ~15)', '(((size_t)this->stateStorage + 15) & ~(size_t)15)'),
        ('SetWorldMatrix_MAYBE(DWORD matrix) {\n\tg_drawGraphics->setTransform(7, (D3DMATRIX *)matrix);', 'SetWorldMatrix_MAYBE(D3DMATRIX * matrix) {\n\tg_drawGraphics->setTransform(7, matrix);'),
        ('CBufferEntryList::SetMemory(DWORD vertexData, DWORD indexData) {', 'CBufferEntryList::SetMemory(void * vertexData, void * indexData) {'),
    ],
    'MUSASHI/CBufferEntryList.hpp': [
        ('SetWorldMatrix_MAYBE(DWORD matrix);', 'SetWorldMatrix_MAYBE(D3DMATRIX * matrix);'),
        ('SetMemory(DWORD vertexData, DWORD indexData);', 'SetMemory(void * vertexData, void * indexData);'),
        ('DWORD vertexMemory;  ', 'void * vertexMemory;'),
        ('DWORD indexMemory;  ', 'void * indexMemory;'),
    ],
    'MUSASHI/CMGameGL.hpp': [
        ('DWORD vertexMemory;', 'void * vertexMemory;'),
        ('DWORD indexMemory;', 'void * indexMemory;'),
        ('virtual DWORD   __stdcall getManyThings(UINT type, void * outOrIndex);', 'virtual size_t  __stdcall getManyThings(UINT type, size_t outOrIndex);'),
        ('LoadTexture(UINT slot, TextureDesc * desc);', 'LoadTexture(size_t slot, TextureDesc * desc);'),
        ('CreateVertexShader(DWORD declaration, DWORD * function,', 'CreateVertexShader(size_t declaration, DWORD * function,'),
        ('setTextureOps(UINT stage, DWORD setting);', 'setTextureOps(UINT stage, size_t setting);'),
        ('SetMaterialPart(int index, UINT what, UINT data);', 'SetMaterialPart(int index, UINT what, size_t data);'),
        ('DWORD                          window;', 'HWND__ *                       window;'),
    ],
    'MUSASHI/ShadowVolumes.cpp': [
        ('(((DWORD)g_lightVectorStorage + 15) & ~15)', '(((size_t)g_lightVectorStorage + 15) & ~(size_t)15)'),
    ],
    'MUSASHI/CInputDevice.hpp': [
        ('Initialize(DWORD manager, DWORD window,', 'Initialize(void * manager, HWND window,'),
        ('DWORD                 manager;', 'void *                manager;'),
        ('ApplyCooperativeLevel(DWORD hwnd, DWORD flags)',
         'ApplyCooperativeLevel(HWND hwnd, DWORD flags)'),
        ('DWORD                 window;      // 0x10',
         'HWND__ *              window;      // 0x10'),
    ],
    'MUSASHI/CInputDevice.cpp': [
        ('CInputDevice::Initialize(DWORD manager, DWORD window,', 'CInputDevice::Initialize(void * manager, HWND window,'),
        ('DWORD mapping = (DWORD)data.held;', 'BYTE * mapping = (BYTE *)data.held;'),
        ('mapped = *(DWORD *)(entry + mapping);\n     value = values[offset];', 'mapped = *(DWORD *)(mapping + entry);\n     value = values[offset];'),
        ('mapped = *(DWORD *)(entry + mapping);\n     value = *(DWORD *)(values + offset);', 'mapped = *(DWORD *)(mapping + entry);\n     value = *(DWORD *)(values + offset);'),
        ('CInputDevice::ApplyCooperativeLevel(DWORD hwnd, DWORD flags)',
         'CInputDevice::ApplyCooperativeLevel(HWND hwnd, DWORD flags)'),
    ],
    'MUSASHI/ControllerCOM_MAYBEInterface.hpp': [
        ('Initialize(DWORD manager, DWORD window, IDirectInputDevice8 * device) = 0;', 'Initialize(void * manager, HWND window, IDirectInputDevice8 * device) = 0;'),
        ('CreateController(void * entry, DWORD * out) = 0;', 'CreateController(void * entry, CController * * out) = 0;'),
        ('FindDevice(void * key, UINT kindAndIndex, IInputDevice * * out) = 0;', 'FindDevice(size_t key, UINT kindAndIndex, IInputDevice * * out) = 0;'),
        ('Initialize(DWORD instance, DWORD window, DWORD unused) = 0;',
         'Initialize(void * instance, HWND window, DWORD unused) = 0;'),
        ('ApplyCooperativeLevel(DWORD hwnd, DWORD flags) = 0;',
         'ApplyCooperativeLevel(HWND hwnd, DWORD flags) = 0;'),
        ('CreateInputManager(DWORD instance, DWORD window, DWORD unused, IInputManager * * out',
         'CreateInputManager(void * instance, HWND window, DWORD unused, IInputManager * * out'),
    ],
    'MUSASHI/CInputManager.hpp': [
        ('CreateController(void * entry, DWORD * out);', 'CreateController(void * entry, CController * * out);'),
        ('FindDevice(void * key, UINT kindAndIndex, IInputDevice * * out);', 'FindDevice(size_t key, UINT kindAndIndex, IInputDevice * * out);'),
        ('Initialize(DWORD instance, DWORD window, DWORD unused);',
         'Initialize(void * instance, HWND window, DWORD unused);'),
        ('DWORD                 window;     // 0x10',
         'HWND__ *              window;     // 0x10'),
        ('DWORD                 instance;   // 0x0C',
         'void *                instance;   // 0x0C'),
    ],
    'MUSASHI/CInputManager.cpp': [
        ('object->Initialize((DWORD)con, con->window, lower);', 'object->Initialize(con, con->window, lower);'),
        ('CInputManager::CreateController(void * entry, DWORD * out) {', 'CInputManager::CreateController(void * entry, CController * * out) {'),
        ('*out = (DWORD)object;', '*out = object;'),
        ('this->CreateController(&setup->entries[i],(DWORD *)&this->controllers[i]);', 'this->CreateController(&setup->entries[i], &this->controllers[i]);'),
        ('CInputManager::FindDevice(void * key, UINT kindAndIndex, IInputDevice * * out) {', 'CInputManager::FindDevice(size_t key, UINT kindAndIndex, IInputDevice * * out) {'),
        ('if (key != NULL) {\n\t\t\t\t\tif ((BYTE)(kindAndIndex >> 8) == 1) {', 'if (key != 0) {\n\t\t\t\t\tif ((BYTE)(kindAndIndex >> 8) == 1) {'),
        ('CInputManager::Initialize(DWORD instance, DWORD window, DWORD unused) {',
         'CInputManager::Initialize(void * instance, HWND window, DWORD unused) {'),
    ],
    'MUSASHI/CController.hpp': [
        ('DWORD           initialized;', 'IUnknown *      initialized;'),
        ('GetDevice(DWORD key, UINT kindAndIndex, CInputDevice * * out);', 'GetDevice(size_t key, UINT kindAndIndex, CInputDevice * * out);'),
    ],
    'MUSASHI/Controller.cpp': [
        ('this->initialized = (DWORD)source;', 'this->initialized = source;'),
        ('CController::GetDevice(DWORD key, UINT kindAndIndex, CInputDevice * * out) {', 'CController::GetDevice(size_t key, UINT kindAndIndex, CInputDevice * * out) {'),
        ('FindDevice((void *)g->key, g->kindAndIndex,', 'FindDevice((size_t)g->key, g->kindAndIndex,'),
    ],
    'MUSASHI/SoundSystemFactory.hpp': [
        ('DWORD bufferFlags;         // 0x0C', 'union { DWORD bufferFlags; void * bufferSlot_; };   // 0x0C, the word of SoundDesc::bufferOrFlags_MAYBE'),
        ('MakeCopy(DWORD a) = 0;', 'MakeCopy(IUnknown * * a) = 0;'),
        ('MakeCopy(SoundObject * item, DWORD out);', 'MakeCopy(SoundObject * item, IUnknown * * out);'),
        ('CreateSoundSystem(DWORD window, IUnknown', 'CreateSoundSystem(HWND window, IUnknown'),
        ('CreateDirectSound(DWORD window);', 'CreateDirectSound(HWND window);'),
        ('DWORD window;                     // 0x10', 'HWND window;                      // 0x10'),
        ('DWORD formatOrSource_MAYBE;', 'void * formatOrSource_MAYBE;'),
        ('DWORD valueOrSize_MAYBE;', 'void * valueOrSize_MAYBE;'),
        ('DWORD soundFormat_MAYBE;', 'void * soundFormat_MAYBE;'),
        ('DWORD streamFormat_MAYBE;', 'void * streamFormat_MAYBE;'),
        ('OpenStream(DWORD a, DWORD b, const char * path, DWORD d, DWORD e, IFileStream * * file, DWORD g);', 'OpenStream(DWORD a, const char * b, const char * path, DWORD d, DWORD e, IFileStream * * file, IUnknown * g);'),
    ],
    'MUSASHI/CSoundManager.hpp': [
        ('CreateDirectSound(DWORD window) = 0;', 'CreateDirectSound(HWND window) = 0;'),
    ],
    'MUSASHI/CStreamSound.hpp': [
        ('MakeCopy(DWORD a) { return E_NOTIMPL; }', 'MakeCopy(IUnknown * * a) { return E_NOTIMPL; }'),
    ],
    'MUSASHI/SoundManager.cpp': [
        ('HRESULT __stdcall CSoundManager::CreateSound(SoundCreationEntry * desc) {', '// the record the manager builds is the object'+chr(39)+'s description, whatever the size of a pointer\ntemplate<int A, int B> struct Probe { static_assert(A == B, "probe"); }; Probe<sizeof(SoundCreationRecord), sizeof(SoundDesc)> probe1; Probe<offsetof(SoundCreationRecord, name2), offsetof(SoundDesc, secondName_MAYBE)> probe2; Probe<offsetof(SoundCreationRecord, streamFormat_MAYBE), offsetof(SoundDesc, format)> probe3; static_assert(sizeof(SoundCreationRecord) == sizeof(SoundDesc), "SoundCreationRecord is not SoundDesc");\nstatic_assert(offsetof(SoundCreationRecord, name2) == offsetof(SoundDesc, secondName_MAYBE), "SoundCreationRecord::name2");\nstatic_assert(offsetof(SoundCreationRecord, streamFormat_MAYBE) == offsetof(SoundDesc, format), "SoundCreationRecord::streamFormat");\nstatic_assert(offsetof(SoundCreationRecord, loopStart_MAYBE) == offsetof(SoundDesc, mediaCount), "SoundCreationRecord::loopStart");\nHRESULT __stdcall CSoundManager::CreateSound(SoundCreationEntry * desc) {'),
        ('CSoundManager::MakeCopy(SoundObject * item, DWORD out) {', 'CSoundManager::MakeCopy(SoundObject * item, IUnknown * * out) {'),
        ('record.valueOrSize_MAYBE = desc->dataSize_MAYBE;', 'record.valueOrSize_MAYBE = (void *)(size_t)desc->dataSize_MAYBE;'),
        ('desc->size == 0x38 &&', 'desc->size == sizeof(SoundCreationEntry) &&'),
        ('setup->size != 0xC)', 'setup->size != sizeof(SoundSetup))'),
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
        ('const char * d, CEventGroup * * out, DWORD e);', 'const char * d, CEventGroup * * out, IUnknown * e);'),
    ],
    'MUSASHI/CAlertableThread.hpp': [
        ('MakeNamedEvent(DWORD a, DWORD b, DWORD c, DWORD d, void * * out', 'MakeNamedEvent(void * a, DWORD b, DWORD c, const char * d, void * * out'),
        ('AlertCallback)(CAlertableThread * self, DWORD index, DWORD param);', 'AlertCallback)(CAlertableThread * self, DWORD index, void * param);'),
        ('StartThread(void * extra, AlertCallback callback, DWORD param, DWORD flags);', 'StartThread(void * extra, AlertCallback callback, void * param, DWORD flags);'),
        ('DWORD param;                       // 0x1C', 'void * param;                      // 0x1C'),
    ],
    'MUSASHI/EventEntryPoints.cpp': [
        ('MakeNamedEvent(DWORD a, DWORD b, DWORD c, DWORD d, IUnknown * * out, IUnknown * outer);', 'MakeNamedEvent(void * a, DWORD b, DWORD c, const char * d, IUnknown * * out, IUnknown * outer);'),
        ('MakeNamedEvent(DWORD a, DWORD b, DWORD c, DWORD d, IUnknown * * out, IUnknown * outer) {', 'MakeNamedEvent(void * a, DWORD b, DWORD c, const char * d, IUnknown * * out, IUnknown * outer) {'),
        ('MakeEvent((void *)a, b, c, (const char *)d);', 'MakeEvent(a, b, c, d);'),
    ],
    'MUSASHI/FileStream.hpp': [
        ('SetLength(DWORD a) = 0;', 'SetLength(ULONGLONG * a) = 0;'),
        ('SetLength(DWORD a);', 'SetLength(ULONGLONG * a);'),
        ('StartAlertableThread(ISyncObject * sync, int (__stdcall * callback)(DWORD, DWORD, CFileStream *), CFileStream * param, DWORD zero, ISyncObject * * out, DWORD zero2);', 'StartAlertableThread(ISyncObject * sync, int (__stdcall * callback)(void *, DWORD, CFileStream *), CFileStream * param, DWORD zero, ISyncObject * * out, IUnknown * zero2);'),
        ('MakeNamedEvent(DWORD a, DWORD b, DWORD c, DWORD d, ISyncObject * * out, DWORD e);', 'MakeNamedEvent(void * a, DWORD b, DWORD c, const char * d, ISyncObject * * out, IUnknown * e);'),
    ],
    'MUSASHI/FileStream.cpp': [
        ('CFileStream::SetLength(DWORD a) {', 'CFileStream::SetLength(ULONGLONG * a) {'),
        ('SetLength((ULONGLONG *)a);', 'SetLength(a);'),
        ('int __stdcall TimerReadStep(DWORD a, DWORD b, CFileStream * self) {', 'int __stdcall TimerReadStep(void * a, DWORD b, CFileStream * self) {'),
    ],
    'MUSASHI/CWave.hpp': [
        ('SetLength(DWORD a) = 0;', 'SetLength(ULONGLONG * a) = 0;'),
        ('SetLength(DWORD a) { if (stream != NULL)', 'SetLength(ULONGLONG * a) { if (stream != NULL)'),
        ('SetLength(DWORD a) { if (reader != NULL)', 'SetLength(ULONGLONG * a) { if (reader != NULL)'),
        ('Open(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e);', 'Open(DWORD a, size_t b, size_t c, DWORD d, DWORD e);'),
        ('OpenWave(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e);', 'OpenWave(DWORD a, size_t b, size_t c, DWORD d, DWORD e);'),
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
        ('\tFileSectionEntry first; // 0x10\n'
         '};\n',
         '\tFileSectionEntry first; // 0x10\n'
          '};\n'
          "// An entry's data and the entry after it: the offsets are from the start of the section that holds the entry.\n"
          'inline void * SectionData(FileSection * section, FileSectionEntry * entry) { return (BYTE *)section + entry->offset; }\n'
          'inline FileSectionEntry * SectionNext(FileSection * section, FileSectionEntry * entry) { return (FileSectionEntry *)((BYTE *)section + entry->next); }\n'),
        ('typedef BOOL   (FileManager::*FileInitializer)(UINT id);', 'typedef BOOL   (FileManager::*FileInitializer)(size_t id);'),
        ('typedef BOOL   (FileManager::*FileChecker)(UINT id);', 'typedef BOOL   (FileManager::*FileChecker)(size_t id);'),
        ('typedef void * (FileManager::*FileGetter)(UINT id, UINT y, UINT z);', 'typedef void * (FileManager::*FileGetter)(size_t id, UINT y, UINT z);'),
        ('typedef void   (FileManager::*FileFreer)(UINT id);', 'typedef void   (FileManager::*FileFreer)(size_t id);'),
        ('UINT currentFileId; // 0x4C', 'size_t currentFileId; // a number, or the address of a path for the type eFILETYPE_CACHETABLEENTRY'),
        ('BOOL QueueFile(eFILETYPE FileType, UINT dwFileId);', 'BOOL QueueFile(eFILETYPE FileType, size_t dwFileId);'),
        ('BOOL checkCacheTableEntry(char * id);', 'BOOL checkCacheTableEntry(size_t id);'),
        ('void * getCacheTableEntry(char * id, UINT y, UINT z);', 'void * getCacheTableEntry(size_t id, UINT y, UINT z);'),
        ('BOOL initCacheTableEntry(char * path);', 'BOOL initCacheTableEntry(size_t path);'),
        ('void freeStage_MAYBE1(char * path);', 'void freeStage_MAYBE1(size_t id);'),
        ('\tMissionBin *        buf;\n',
         '\tMissionBin *        buf;       // the file, which the game frees\n\tMissionBin *        built;     // what WideLoadMission built from it: what getMissionBin returns\n'),
        ('void resolveMissionBinPtrs(MissionBin * mssn);\n',
         'void resolveMissionBinPtrs(MissionBin * mssn);\nMissionBin * WideLoadMission(void * block);   // src/JSRF/Files/WideMission.cpp\n'),
        ('struct EndingEntry;\n',
         'struct DemoEntry;\n'),
        ('\tEndingEntry * entries; // 0x1794',
         '\tDemoEntry * entries; // 0x1794'),
        ('\tEndingEntry * entries; // 0x17D8',
         '\tDemoEntry * entries; // 0x17D8'),
    ],
    'JSRF/Files/IconAndSprNormLoaders.hpp': [
        ('\tDWORD          device;  ', '\tCBufferEntryList * device;'),
    ],
    'MUSASHI/MGameGL.hpp': [
        ('extern DWORD          g_device;', 'extern D3DDevice *   g_device;'),
        ('SetLightProperty(UINT index, UINT what, DWORD data);', 'SetLightProperty(UINT index, UINT what, size_t data);'),
    ],
    'MUSASHI/MGameGL.cpp': [
        ('extern DWORD g_device;', 'extern D3DDevice * g_device;'),
        ('D3DResource_Register(vertexBuffer, (PVOID)desc->vertexMemory);', 'D3DResource_Register(vertexBuffer, desc->vertexMemory);'),
        ('indexBuffer->Data = desc->indexMemory;', 'indexBuffer->Data = (size_t)desc->indexMemory;'),
        ('(BYTE *)(((DWORD)mem + 0x1F) & 0xFFFFFFE0);\n\t\t\t\tReadBytes((HANDLE)desc->data, aligned, size);\n\t\t\t\tSwizzleLevel((BYTE *)rect', '(BYTE *)(((size_t)mem + 0x1F) & ~(size_t)0x1F);\n\t\t\t\tReadBytes((HANDLE)desc->data, aligned, size);\n\t\t\t\tSwizzleLevel((BYTE *)rect'),
        ('(BYTE *)(((DWORD)mem + 0x1F) & 0xFFFFFFE0);\n\t\t\tReadBytes((HANDLE)desc->data, aligned, size);\n\t\t\tSwizzleLevel((BYTE *)box', '(BYTE *)(((size_t)mem + 0x1F) & ~(size_t)0x1F);\n\t\t\tReadBytes((HANDLE)desc->data, aligned, size);\n\t\t\tSwizzleLevel((BYTE *)box'),
        ('(BYTE *)(((UINT)mem + 0x1F) & 0xFFFFFFE0);', '(BYTE *)(((size_t)mem + 0x1F) & ~(size_t)0x1F);'),
        ('CMGameGL::setTextureOps(UINT stage, DWORD setting) {', 'CMGameGL::setTextureOps(UINT stage, size_t setting) {'),
        ('CMGameGL::SetMaterialPart(int index, UINT what, UINT data) {', 'CMGameGL::SetMaterialPart(int index, UINT what, size_t data) {'),
        ('CMGameGL::CreateVertexShader(DWORD declaration, DWORD * function,', 'CMGameGL::CreateVertexShader(size_t declaration, DWORD * function,'),
        ('CMGameGL::LoadTexture(UINT slot, TextureDesc * desc) {', 'CMGameGL::LoadTexture(size_t slot, TextureDesc * desc) {'),
        ('} else if (slot & 0xFFFF0000) {', '} else if (slot & ~(size_t)0xFFFF) {'),
        ('HRESULT CVertexShader::LoadShader(DWORD declaration, DWORD * function, DWORD mode) {', 'HRESULT CVertexShader::LoadShader(size_t declaration, DWORD * function, DWORD mode) {'),
        ('this->declaration = declaration;\n\tif (declaration & 0xFFFF0000) {', 'this->declaration = (void *)declaration;\n\tif (declaration & ~(size_t)0xFFFF) {'),
        ('this->sub.GetVertexSize(declaration);', 'this->sub.GetVertexSize((DWORD)declaration);'),
        ('if (mode == 1) {\n\t\tDWORD handle = this->declaration;', 'if (mode == 1) {\n\t\tDWORD handle = (DWORD)(size_t)this->declaration;'),
        ('ReadBytes(hFile, mem, size);\n\t\t\t\tDWORD handle = this->declaration;', 'ReadBytes(hFile, mem, size);\n\t\t\t\tDWORD handle = (DWORD)(size_t)this->declaration;'),
        ('DWORD value = this->declaration;\n\t\tif (value & 0xFFFF0000) {', 'size_t value = (size_t)this->declaration;\n\t\tif (value & ~(size_t)0xFFFF) {'),
        ('this->sub.WriteVertexDeclaration(value, declaration,', 'this->sub.WriteVertexDeclaration((DWORD)value, declaration,'),
    ],
    'MUSASHI/GraphicsInitialize.cpp': [
        ('DWORD g_device = 0;', 'D3DDevice * g_device = 0;'),
        ('D3DDevice_AddRef(); return g_device;', 'D3DDevice_AddRef(); return (DWORD)g_device;'),
        ('DWORD __stdcall CMGameGL::getManyThings(UINT type, void * outOrIndex) {', 'size_t __stdcall CMGameGL::getManyThings(UINT type, size_t outOrIndex) {'),
        ('case 0: return (DWORD)g_direct3D;', 'case 0: return (size_t)g_direct3D;'),
        ('D3DDevice_AddRef(); return (DWORD)g_device;', 'D3DDevice_AddRef(); return (size_t)g_device;'),
        ('return (DWORD)surface;\n\tcase 3:', 'return (size_t)surface;\n\tcase 3:'),
        ('return (DWORD)surface;\n\tcase 4:', 'return (size_t)surface;\n\tcase 4:'),
        ('if ((UINT)outOrIndex < g_lenOfSomeTextureArray) {\n\t\t\tD3DTexture * texture = g_someTextureArray[(UINT)outOrIndex];', 'if (outOrIndex < g_lenOfSomeTextureArray) {\n\t\t\tD3DTexture * texture = g_someTextureArray[outOrIndex];'),
        ('return (DWORD)texture;', 'return (size_t)texture;'),
        ('case 5: if (outOrIndex != NULL) *(D3DLIGHT8 *)outOrIndex = g_sceneLighting.light; return (DWORD)&g_sceneLighting.light;', 'case 5: if (outOrIndex != 0) *(D3DLIGHT8 *)outOrIndex = g_sceneLighting.light; return (size_t)&g_sceneLighting.light;'),
        ('case 6: if (outOrIndex != NULL) *(D3DMATERIAL8 *)outOrIndex = *g_material; return (DWORD)g_material;', 'case 6: if (outOrIndex != 0) *(D3DMATERIAL8 *)outOrIndex = *g_material; return (size_t)g_material;'),
        ('case 7: if (outOrIndex != NULL) *(D3DVECTOR *)outOrIndex = *(D3DVECTOR *)&g_sceneLighting.direction; return (DWORD)&g_sceneLighting.direction;', 'case 7: if (outOrIndex != 0) *(D3DVECTOR *)outOrIndex = *(D3DVECTOR *)&g_sceneLighting.direction; return (size_t)&g_sceneLighting.direction;'),
        ('case 8: if (outOrIndex != NULL) *(D3DVECTOR *)outOrIndex = *(D3DVECTOR *)&g_sceneLighting.halfVector_MAYBE; return (DWORD)&g_sceneLighting.halfVector_MAYBE;', 'case 8: if (outOrIndex != 0) *(D3DVECTOR *)outOrIndex = *(D3DVECTOR *)&g_sceneLighting.halfVector_MAYBE; return (size_t)&g_sceneLighting.halfVector_MAYBE;'),
    ],
    # the action manager's globals that hold a pointer: a table of pointers beside the numbers (SetGlobalPointer, GetGlobalPointer)
    'JSRF/Event/Action.hpp': [
        ('	unsigned     m_depthBufferKey1_MAYBE;\n\n	CActMan(unsigned *, unsigned);',
         '	unsigned     m_depthBufferKey1_MAYBE;\n	void *        m_GlobalPointers[GLOBAL_CNT];   // the pointers kept by SetGlobalPointer; last, so that no member moves\n\n	CActMan(unsigned *, unsigned);'),
        ('	DWORD GetGlobal(eGLOBAL Index);\n',
         '	DWORD GetGlobal(eGLOBAL Index);\n	void  SetGlobalPointer(eGLOBAL Index, void * p);\n	void * GetGlobalPointer(eGLOBAL Index);\n'),
        ('unsigned     m_musashiWindow;', 'HWND__ *     m_musashiWindow;'),
        ('CActMan(unsigned *, unsigned);', 'CActMan(unsigned *, HWND);'),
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
    # the state hash of a versus game takes of a global that holds a pointer only that it is set
    'JSRF/Player/CPlayer.cpp': [
        ('		DWORD value = g_lpActMan->GetGlobal((eGLOBAL)g);',
         '		DWORD value = g_lpActMan->GetGlobalPointer((eGLOBAL)g) ? 1 : g_lpActMan->GetGlobal((eGLOBAL)g);'),
    ],
    # CRI, the audio streaming library: pointers kept in integers, declared as pointers (tools/widecheck.py CRI/)
    'CRI/adx_baif.c': [
        ('data = (Uint8 *)ofst + (Uint32)p;', 'data = p + ofst;'),
    ],
    # the history ring keeps the handle it was called for: a pointer (the ring's entries stay 16 bytes, __ptr32)
    'CRI/adx_fs.c': [
        ('	Sint32 a;\n	Sint32 b;\n	Sint32 c;\n} ADXF_HSTRY;', '	void *a;\n	Sint32 b;\n	Sint32 c;\n} ADXF_HSTRY;'),
        ('void adxf_SetCmdHstry(Sint32 cmd, Sint32 phase, Sint32 a, Sint32 b, Sint32 c)', 'void adxf_SetCmdHstry(Sint32 cmd, Sint32 phase, void *a, Sint32 b, Sint32 c)'),
        ('adxf_SetCmdHstry(5, 0, (Sint32)adxf, -1, -1);', 'adxf_SetCmdHstry(5, 0, adxf, -1, -1);'),
        ('adxf_SetCmdHstry(5, 1, (Sint32)adxf, -1, -1);', 'adxf_SetCmdHstry(5, 1, adxf, -1, -1);'),
        ('adxf_SetCmdHstry(3, 0, (Sint32)adxf, -1, -1);', 'adxf_SetCmdHstry(3, 0, adxf, -1, -1);'),
        ('adxf_SetCmdHstry(3, 1, (Sint32)adxf, -1, -1);', 'adxf_SetCmdHstry(3, 1, adxf, -1, -1);'),
    ],
    'CRI/adxf_ini.c': [
        ('	Sint32 a;\n	Sint32 b;\n	Sint32 c;\n} ADXF_HSTRY;', '	void *a;\n	Sint32 b;\n	Sint32 c;\n} ADXF_HSTRY;'),
    ],
    # the trap and the filter are function pointers with their objects (the callbacks are called with the object first)
    'CRI/adx_sjd.c': [
        ('n = ADXPD_GetNumBlk(sjd->adxb);', 'n = sjd->adxb->smplblk;   // the accessor ADXPD_GetNumBlk is folded with the decoder'+chr(39)+'s own in the original, both read +0x10'),
        ('return ADXPD_GetNumBlk(sjd->adxb);', 'return sjd->adxb->smplblk;   // folded with ADXPD_GetNumBlk in the original: both read +0x10'),
        ('typedef struct {\n	Sint8 used;\n	Sint8 stat;\n	Sint8 maxNch;',
         'typedef void (*ADXSJD_TRAPFUNC)(void *obj);\ntypedef void (*ADXSJD_FLTFUNC)(void *obj, Sint32 ch, Sint8 *data, Sint32 len);\n\ntypedef struct {\n	Sint8 used;\n	Sint8 stat;\n	Sint8 maxNch;'),
        ('	// Layout: stand-in (the trap and filter callbacks are kept as Sint32 words and cast to function types at each call)\n	Sint32 trapFunc;\n	Sint32 trapObj;\n	Sint32 fltFunc_MAYBE[2];',
         '	ADXSJD_TRAPFUNC trapFunc;\n	void *trapObj;\n	ADXSJD_FLTFUNC fltFunc_MAYBE;\n	void *fltObj_MAYBE;'),
        ('extern Sint32 ADXB_GetPcmBuf(ADXB_OBJ *adxb);', 'extern Sint8 *ADXB_GetPcmBuf(ADXB_OBJ *adxb);'),
        ('extern void ADXB_EntryGetWrFunc_MAYBE(ADXB_OBJ *adxb, Sint32 (*func)(ADX_SJD *, Sint32 *, Sint32 *, Sint32 *), ADX_SJD *obj);',
         'extern void ADXB_EntryGetWrFunc_MAYBE(ADXB_OBJ *adxb, Sint8 *(*func)(ADX_SJD *, Sint32 *, Sint32 *, Sint32 *), ADX_SJD *obj);'),
        ('Sint32 adxsjd_get_wr(ADX_SJD *sjd, Sint32 *p, Sint32 *n, Sint32 *total)', 'Sint8 *adxsjd_get_wr(ADX_SJD *sjd, Sint32 *p, Sint32 *n, Sint32 *total)'),
        ('		if (sjd->fltFunc_MAYBE[0] != 0)\n			((void (*)(Sint32, Sint32, Sint8 *, Sint32))sjd->fltFunc_MAYBE[0])(sjd->fltFunc_MAYBE[1], i, x.data, x.len);',
         '		if (sjd->fltFunc_MAYBE != 0)\n			sjd->fltFunc_MAYBE(sjd->fltObj_MAYBE, i, x.data, x.len);'),
        ('sjd->trapFunc != 0)\n		((void (*)(Sint32))sjd->trapFunc)(sjd->trapObj);', 'sjd->trapFunc != 0)\n		sjd->trapFunc(sjd->trapObj);'),
        ('void ADXSJD_EntryTrapFunc(ADX_SJD *sjd, Sint32 func, Sint32 obj)', 'void ADXSJD_EntryTrapFunc(ADX_SJD *sjd, void (*func)(void *obj), void *obj)'),
        ('	sjd->fltFunc_MAYBE[0] = 0;\n	sjd->fltFunc_MAYBE[1] = 0;', '	sjd->fltFunc_MAYBE = 0;\n	sjd->fltObj_MAYBE = 0;'),
    ],
    'CRI/adx_tlk.c': [
        ('wk = (Sint8 *)(((Uint32)work + 63) & 0xffffffc0);', 'wk = (Sint8 *)(((P32_SIZE)work + 63) & ~(P32_SIZE)63);'),
        ('remain = worksize - ((Sint32)wk - (Sint32)work);', 'remain = worksize - (Sint32)(wk - (Sint8 *)work);'),
    ],
    # the settings word is the address of the work-directory string cvfssetbuf copies
    'CRI/adx_tlk2.c': [
        ('void initAdxDevices(Sint32 *settings_MAYBE)', 'void initAdxDevices(char **settings_MAYBE)'),
    ],
    'JSRF/Sound/MusicAndVoiceLines.hpp': [
        ('extern "C" void initAdxDevices(UINT * settings_MAYBE);', 'extern "C" void initAdxDevices(char ** settings_MAYBE);'),
        ('ADXM_SetupThrd_MAYBE(int priority_MAYBE);', 'ADXM_SetupThrd_MAYBE(void * priority_MAYBE);'),
    ],
    'CRI/adx_xb.c': [
        ('void ADXXB_SetupSound(Sint32 directSound_MAYBE)', 'void ADXXB_SetupSound(void *directSound_MAYBE)'),
    ],
    'CRI/cri_ext.h': [
        ('extern Sint32 cvFsAddDev(const char *name, void (*func)(), void *arg);', 'extern void cvFsAddDev(char *name, void *(*func)(void), void *arg);'),
        ('extern void cvFsSetDefDev(const char *name);', 'extern void cvFsSetDefDev(char *name);'),
        ('extern void mfCiGetInterface();\nextern void wxCiGetInterface();', 'extern void *mfCiGetInterface(void);\nextern void *wxCiGetInterface(void);'),
        ('extern void cvfssetbuf(Sint32 buf);', 'extern void cvfssetbuf(char *s);'),
        ('extern void mwRnaSetupSnd(Sint32 a, Sint32 b);', 'struct MWRNA_LOCK_IF;\nextern void mwRnaSetupSnd(struct MWRNA_LOCK_IF *iface, void *arg);'),
    ],
    # the buffer of a read is a pointer down the device interface (the devices' own functions take a void *)
    'CRI/cri_cvfs.c': [
        ('	Sint32 (*reqrd)(void *obj, Sint32 a, Sint32 b);', '	Sint32 (*reqrd)(void *obj, Sint32 nsct, void *buf);'),
        ('Sint32 cvFsReqRd(CVFS_HANDLE *h, Sint32 a, Sint32 b)', 'Sint32 cvFsReqRd(CVFS_HANDLE *h, Sint32 nsct, void *buf)'),
        ('ret = h->vtbl->reqrd(h->obj, a, b);', 'ret = h->vtbl->reqrd(h->obj, nsct, buf);'),
        ('void cvFsAddDev(const char *name, CVFS_DEVIF *(*func)(void), void *unused)', 'void cvFsAddDev(char *name, CVFS_DEVIF *(*func)(void), void *unused)'),
    ],
    'CRI/adx_stmc.c': [
        ('extern Sint32 cvFsReqRd(void *fh, Sint32 nsect, Sint8 *buf);', 'extern Sint32 cvFsReqRd(void *fh, Sint32 nsect, void *buf);'),
    ],
    'CRI/adx_rnas.c': [
        ('extern void mwRnaSetStmHdInfo(ADXRNA rna, Sint32 b, Sint32 *out);', 'extern void mwRnaSetStmHdInfo(ADXRNA rna, void *b, Sint32 *out);'),
        ('Sint32 ADXRNA_SetStmHdInfo(ADXRNA rna, Sint32 b)', 'Sint32 ADXRNA_SetStmHdInfo(ADXRNA rna, void *b)'),
    ],
    'CRI/lsc.c': [
        ('extern void LSC_CallErrFunc(const char *msg, ...);', 'extern void LSC_CallErrFunc(const char *msg, ...);\nextern void ADXSTM_Close(void *stm);'),
        ('extern void LSC_EntryErrFunc(void *func, void *obj);', 'extern void LSC_EntryErrFunc(void (*func)(void *obj, Char8 *msg), void *obj);'),
    ],
    'CRI/mw_rna.c': [
        ('	void (*setStmInfo_MAYBE)(void *drv, Sint32 a, Sint32 b, Sint32 c);', '	void (*setStmInfo_MAYBE)(void *drv, Sint32 a, void *b, Sint32 c);'),
        ('mwg_sndlib_vtbl = &mwg_dmylib_vtbl;', 'mwg_sndlib_vtbl = (struct MWRNA_LOCK_IF *)mwg_dmylib_vtbl;'),
        ('extern void mwRnaErrEntryFunc(Sint32 a, Sint32 b);', 'extern void mwRnaErrEntryFunc(void (*func)(void *obj, Char8 *msg), void *obj);'),
        ('void mwRnaSetStmHdInfo(MWRNA *mwrna, Sint32 a, Sint32 *b)', 'void mwRnaSetStmHdInfo(MWRNA *mwrna, void *a, Sint32 *b)'),
        ('	Sint32 i;\n	Sint32 buf;\n	if (n < rna->bufSize - rna->flshPos)', '	Sint32 i;\n	P32_SIZE buf;\n	if (n < rna->bufSize - rna->flshPos)'),
        ('buf = (Sint32)mwg_rna_zero_adpcm;', 'buf = (P32_SIZE)mwg_rna_zero_adpcm;'),
        ('buf = (Sint32)mwg_rna_zero;', 'buf = (P32_SIZE)mwg_rna_zero;'),
        ('buf = (buf + 0x20) & ~0x1f;', 'buf = (buf + 0x20) & ~(P32_SIZE)0x1f;'),
    ],
    'CRI/mw_snd.c': [
        ('	// Layout: stand-in (the locked pointer is kept as a Sint32 word)\n	Sint32 lockPtr_MAYBE;', '	void *lockPtr_MAYBE;'),
        ('	void *buf = 0;\n	WAVEFORMATEX wfx;', '	LPDIRECTSOUNDBUFFER buf = 0;\n	WAVEFORMATEX wfx;'),
        ('	Sint64 t0, t1;\n	Uint32 status;', '	Sint64 t0, t1;\n	DWORD status;'),
        ('	void *p1, *p2;\n	Uint32 len1, len2;\n	if (IDirectSoundBuffer_Lock(', '	void *p1, *p2;\n	DWORD len1, len2;\n	if (IDirectSoundBuffer_Lock('),
        ('h->lockPtr_MAYBE = (Sint32)p1;', 'h->lockPtr_MAYBE = p1;'),
        ('	Uint32 play, write;', '	DWORD play, write;'),
        ('	void *p1, *p2;\n	Uint32 len1, len2;\n	void *dsb;', '	void *p1, *p2;\n	DWORD len1, len2;\n	void *dsb;'),
    ],
    # TalkEventFile is CTalkEvent's view of FileManager's TalkEventNode (EffectView.hpp): its ten words at 0x5C are the
    # node's lineCounts and lineValuesD_MAYBE, ten pointers, so the members after them sit where the node's do
    'JSRF/Mission/CTalkEvent.hpp': [
        ('	DWORD               lineUnused[10];   // 0x5C',
         '	UINT *              lineUnused[10];   // 0x5C, the node\'s lineCounts and lineValuesD_MAYBE'),
    ],
    'JSRF/Files/TalkEventFiles.cpp': [
        ('RelocateCameraMotion((*link)->anims[i]);',
         '(*link)->anims[i] = (BYTE *)WideLoadCamera((const CameraDisc *)(*link)->anims[i]);'),
    ],
    'JSRF/Hud/Timer.hpp': [
        ('void  __stdcall RelocateCameraMotion(void * data);',
         'void  __stdcall RelocateCameraMotion(void * data);\n#include "../Files/WideFiles.hpp"'),
    ],
    'JSRF/Menu/CUncoveredPauseMenu.hpp': [
        ('// One entry of the demo file (0x1C bytes)\nstruct DemoEntry {\n\tUINT  frames;      // 0x00\n\tDWORD globals[4];  // 0x04, globals 0x14D-0x150\n\tvoid * cameraEntries;\n\tDWORD cameraCount;\n};\n',
         '#include "../Files/WideDemo.hpp"   // DemoEntry and DemoCamEntry, the demo file as it is in memory\n\n'),
        ('// Animation of the camera of an entry (read by SampleCameraAnim)\nstruct DemoCamKeys {\n\tDWORD unused_0x00;\n\tUINT  count;        // 0x04, number of frames\n};\n// One entry of the camera path (0x30 bytes), see CDemoCamera::Exec0Default\nstruct DemoCamEntry {\n\tUINT             frames;   // 0x00, frames to stay on this entry\n\tUINT             flags;    // 0x04\n\tUINT             mode;     // 0x08, below 4: attached to that player\n\tDemoCamKeys * keys;    // 0x0C, animation of the camera, or NULL\n\tD3DVECTOR        eye;      // 0x10\n\tD3DVECTOR        target;   // 0x1C\n\tDWORD            projection_MAYBE; // 0x28\n\tDWORD            angle_MAYBE; // 0x2C\n};\n\n',
         ''),
    ],
    'MUSASHI/CollisionPlane.hpp': [
        # the second and third corner of a triangle plane (MakeTriangle, IsInTriangle) are pointers; the structure stays 0x30 bytes
        ('	void *    unused_0x20;  // second and third point (MakeTriangle)\n	void *    unused_0x24;\n	DWORD     pad_0x28[2];',
         '	union {\n		struct {\n			float * cornerB;   // the second and third corner (MakeTriangle), read by IsInTriangle\n			float * cornerC;\n		};\n		DWORD reserved_0x20[4];   // room for two pointers of 8 bytes\n	};'),
    ],
}

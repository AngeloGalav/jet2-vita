"""Small changes to Jet2's sources for x64 (and the port's test hooks), by file: each (old, new) must occur exactly once in the file as Jet2
has it, so a change upstream that moves the text stops the build instead of passing unpatched. build.py applies
them to build/src. Changes of a function written in assembly are whole functions in x64/<path> instead, and
changes that fit every file are X64_REWRITES of build.py."""

EDITS = {
    # Endless loops are the mixer's to turn, not the game's
    'MUSASHI/SoundBufferPlayback.cpp': [
        ('\t\t\t\t} else {\n\t\t\t\t\tthis->directSoundBuffer->SetLoopRegion(0, this->bufferDesc.dwBufferBytes);\n\t\t\t\t}\n',
         "\t\t\t\t} else if ((a & 2) != 0 && this->loopCount == 0xFFFFFFFF && this->loopStart < this->loopEnd && this->loopEnd <= this->endPosition) {\n\t\t\t\t\t// Port: a sound that goes round for good is turned at its end by the mixer. The game did it, asking every\n\t\t\t\t\t// tick where the sound was, and until it did the buffer went on from its very start: while a stage loads\n\t\t\t\t\t// a tick can take half a second, and the loading screen's loop began again and jumped at random.\n\t\t\t\t\tthis->directSoundBuffer->SetLoopRegion(this->loopStart, this->loopEnd - this->loopStart);\n\t\t\t\t} else {\n\t\t\t\t\tthis->directSoundBuffer->SetLoopRegion(0, this->bufferDesc.dwBufferBytes);\n\t\t\t\t}\n"),
        ('\t\t\t\t\tif (position < this->lastPosition || position >= this->loopEnd || position >= this->endPosition) {\n',
         '\t\t\t\t\t// (port: one the mixer turns, StartPlaying, is past its end only when its loop was changed since)\n\t\t\t\t\tconst BOOL turned = this->loopCount == 0xFFFFFFFF && this->queue.size() == 0 && this->loopStart < this->loopEnd && this->loopEnd <= this->endPosition;\n\t\t\t\t\tconst DWORD past = turned ? this->format->nBlockAlign * 8 : 0;   // (the mixer turns it with the next frame it makes)\n\t\t\t\t\tif ((position < this->lastPosition && !turned) || position >= this->loopEnd + past || position >= this->endPosition + past) {\n'),
    ],
    # A combo's level goes to 8, the ninth row, and the table has eight: the Xbox's linker had the pair behind it there,
    # { 8, 16 }, which nothing names. The Windows build has another table behind it, and a turnaround combo fell from
    # 16 times to 7 at its top. The row is the table's own.
    'JSRF/Player/PlayerCombo.hpp': [('extern int comboMultipliers[8][2];', 'extern int comboMultipliers[9][2];')],
    'JSRF/Player/PlayerCombo.cpp': [(
        'int comboMultipliers[8][2] = { { 1, 1 }, { 2, 2 }, { 4, 4 }, { 8, 8 }, { 8, 0x10 }, { 8, 0x10 }, { 8, 0x10 }, { 8, 0x10 } };',
        'int comboMultipliers[9][2] = { { 1, 1 }, { 2, 2 }, { 4, 4 }, { 8, 8 }, { 8, 0x10 }, { 8, 0x10 }, { 8, 0x10 }, { 8, 0x10 }, { 8, 0x10 } };')],
    # The first X or Y trick of a grind: the animation of the side and the character's own number, 0 to 5 (its .bin's
    # fourth section), twelve animations in all. Jet2 has them as two tables of six, one behind the other on the Xbox; on the
    # Mac and Linux the X tricks that follow are behind the first, and the 17 characters with a number of 3 or more did one of those:
    # Yoyo's first Y was an X trick. The rows are the table's own.
    # The mission objects of kind 28, a flock's birds, are made by the function right after g_missionSpawnFuncs, which has
    # 28: the one of g_eventCallbacks_MAYBE. Here it is the table's last
    # (src/JSRF/Stage/CStageObjectSet.cpp).
    'JSRF/Mission/MissionObjectManager.hpp': [
        ('extern MissionSpawnFunc g_missionSpawnFuncs[0x1c];', 'extern MissionSpawnFunc g_missionSpawnFuncs[0x1d];')],
    'JSRF/Player/PlayerStateTables.hpp': [(
        'extern UINT g_comboSideAnimations_MAYBE[6];', 'extern UINT g_comboSideAnimations_MAYBE[12];')],
    'JSRF/Player/PlayerStateTables.cpp': [(
        'UINT g_comboSideAnimations_MAYBE[6] = { 0x19, 0x1a, 0x21, 0x22, 0x29, 0x2a };',
        'UINT g_comboSideAnimations_MAYBE[12] = { 0x19, 0x1a, 0x21, 0x22, 0x29, 0x2a, 0x31, 0x32, 0x39, 0x3a, 0x41, 0x42 };')],
    # The sun's glare through walls (an original bug, Modern fixes it): the line from the camera to the sun is cut into
    # pieces, each kept as its box, and the test then ran from the box's smallest corner to its largest: the piece
    # itself only when the sun is ahead on all three axes, else its mirror image, which can miss a wall the real line
    # crosses. The piece is the box's diagonal toward the sun.
    'JSRF/Effect/CLensFlare.cpp': [(
        '			if (g_collisionManager.TraceSegment(&query->results, &query->bounds.min, &query->bounds.max, &out, 0xFFFF, -1)) {',
        '''			D3DVECTOR from = query->bounds.min, to = query->bounds.max;
			if (this->sunPosition.x < this->cameraPosition.x) from.x = query->bounds.max.x, to.x = query->bounds.min.x;
			if (this->sunPosition.y < this->cameraPosition.y) from.y = query->bounds.max.y, to.y = query->bounds.min.y;
			if (this->sunPosition.z < this->cameraPosition.z) from.z = query->bounds.max.z, to.z = query->bounds.min.z;
			if (g_collisionManager.TraceSegment(&query->results, &from, &to, &out, 0xFFFF, -1)) {''')],
    # Getters the Xbox's linker folded into one body of another class, which build.py's x64_aliases would link to that
    # body again: it reads a member of CCarriedBall (or CSaveData), whose vtable pointer is eight bytes on x64, so it
    # reads four bytes further on than the other class has its member. Each has a body of its own here.
    'JSRF/Mission/CTalkRegistry.hpp': [('	TalkCharacterNode * GetCharacters();   // the body is CCarriedBall::GetFirstDWORDMember\'s, folded with it',
                                        '	TalkCharacterNode * GetCharacters() { return this->characters; }')],
    'JSRF/Mission/RacePathManager.hpp': [('	StageCollisions * GetCollisions();   // the body is CCarriedBall::GetSecondDWORDMember\'s, folded with it',
                                          '	StageCollisions * GetCollisions() { return this->collisions; }'),
                                         # CSaveData::GetSpawnPosIndex's body reads 0x0C on the Xbox, behind CSaveData's vtable pointer
                                         ("	StageRails * GetRails();             // the body is CSaveData::GetSpawnPosIndex's, folded with it",
                                          '	StageRails * GetRails() { return this->fileRails; }')],
    # the second DWORD of g_Language (videoMode): Language has no vtable, so it does not move on x64
    'JSRF/Files/Language.hpp': [("	UINT GetId_MAYBE(); // the body is CCarriedBall::GetFirstDWORDMember's, folded with it",
                                 '	UINT GetId_MAYBE() { return ((UINT *)this)[1]; }'),
                                # the language chosen in the launcher (host/window.cpp HostLanguage), English when none is:
                                # the USA's code takes English whatever the console's language
                                ('extern const int g_videoModeByStandard[4]; // by video standard: 2 for PAL, else 0',
                                 'extern const int g_videoModeByStandard[4]; // by video standard: 2 for PAL, else 0\nextern "C" int HostLanguage(void);\n'
                                 '#include "Europe.hpp"   // the texts of the language chosen, with a European disc'),
                                ('	Language() : id(eLANGUAGE_EN), reserved_MAYBE(0) {',
                                 '	Language() : id((eLANGUAGE)HostLanguage()), reserved_MAYBE(0) {')],
    # A 32-bit pointer to a base cast straight to the class that has the base further on than its start
    # (CActBase, CPathNode): the current compiler drops the assignment in a loop (the members' walk drew the first
    # one forever, mission 6,15) or fails outright. Through a native pointer first, it is a plain cast.
    'JSRF/Mission/CObjectiveTarget.cpp': [('				member = (CObjectiveTarget *)member->next;',
                                           '				member = (CObjectiveTarget *)(CPathNode *)member->next;')],
    'JSRF/Effect/ShadowVolumes.cpp': [('			node = static_cast<CPathThrower_MAYBE *>(node->next);',
                                       '			node = static_cast<CPathThrower_MAYBE *>((CPathNode *)node->next);')],
    # ADXB keeps its callbacks among its members, so tools/x64rewrite.py leaves its pointers native; but the decoder's
    # ADXPD_GetNumBlk, which the Xbox's linker folded with ADXB's getter of the samples of a block, is called on the
    # ADXB too (ADXSJD_GetBlkSmpl), and reads 0x10 for both. With pd 32-bit, smplblk is at 0x10 again: before it, the
    # format bytes were read as the samples of a block, and no ADX stream (music, voice) ever began to play.
    'CRI/cri_adxb.h': [('	void *pd;', '	void * __ptr32 pd;')],
    # The sound objects' creation record is copied whole into a SoundBlock (CSoundBuffer::AddBlock, StreamSoundOpen),
    # whose directSound is a DWORD: in the record and its SoundDesc view it is an LPDIRECTSOUND, which
    # tools/x64rewrite.py does not see as a pointer (the star is in the typedef), so it stayed eight bytes and
    # everything after it reached the block four bytes early. The sounds of every bank were opened at the address
    # of their flags, and the game had no sound effects. A 32-bit pointer here, as the block has it.
    'MUSASHI/SoundSystemFactory.hpp': [('	LPDIRECTSOUND directSound; // 0x08', '	IDirectSound * directSound; // 0x08')],
    # The effect volume did nothing on x64. CSoundBuffer::GetVolumeFraction never sets its result on success (an
    # original defect): VC7 returns the stack slot of the object's pointer, never negative on the Xbox, and x64 returns
    # whatever is in the register, which SetVolumeRange took for a failure, so no sound of a bank was given its volume.
    'MUSASHI/CSoundBuffer.cpp': [
        ('\tHRESULT hr;\n\tif (this->directSoundBuffer != NULL) {\n\t\tif (out != NULL) {\n\t\t\t*out = this->frequency;',
         '\tHRESULT hr = S_OK;\n\tif (this->directSoundBuffer != NULL) {\n\t\tif (out != NULL) {\n\t\t\t*out = this->frequency;'),
        ('\tHRESULT hr;\n\tif (this->directSoundBuffer != NULL) {\n\t\tint fraction;\n\t\tint level = this->volume;',
                                  '\tHRESULT hr = S_OK;\n\tif (this->directSoundBuffer != NULL) {\n\t\tint fraction;\n\t\tint level = this->volume;')],
    'MUSASHI/CStreamSound.cpp': [
        ('\tHRESULT hr;\n\tif (this->directSoundBuffer != NULL) {\n\t\tif (out != NULL) {\n\t\t\t*out = this->frequency;',
         '\tHRESULT hr = S_OK;\n\tif (this->directSoundBuffer != NULL) {\n\t\tif (out != NULL) {\n\t\t\t*out = this->frequency;'),
        ('\tHRESULT hr;\n\tif (this->stream != NULL) {\n\t\tif (position != NULL) {\n\t\t\tUINT index = 0;',
         '\tHRESULT hr = S_OK;\n\tif (this->stream != NULL) {\n\t\tif (position != NULL) {\n\t\t\tUINT index = 0;'),
        ('\tHRESULT hr;\n\tif (this->directSoundBuffer != NULL) {\n\t\tint fraction;\n\t\tint level = this->volume;',
                                  '\tHRESULT hr = S_OK;\n\tif (this->directSoundBuffer != NULL) {\n\t\tint fraction;\n\t\tint level = this->volume;')],
    'MUSASHI/CSoundBuffer.hpp': [
        ('GetVolumeFractionInline(int * out) {\n\t\tHRESULT hr;',
         'GetVolumeFractionInline(int * out) {\n\t\tHRESULT hr = S_OK;'),
        ('	LPDIRECTSOUND  directSound;  // 0x008', '	IDirectSound *  directSound;  // 0x008')],
    # the export block's matrix slot is a native float * (g_lpMatrixStackHead): a 32-bit view of it, its upper half
    # being zero below 2 GB
    'MUSASHI/MMatrix.cpp': [
        ('	g_MMatrixExport.m_lplpCurrentMatrix = g_lplpCurrentMatrix;', '	g_MMatrixExport.m_lplpCurrentMatrix = (float * __ptr32 *)g_lplpCurrentMatrix;'),
        ('			g_lplpCurrentMatrix = lpState->m_lplpCurrentMatrix;', '			g_lplpCurrentMatrix = (float * *)lpState->m_lplpCurrentMatrix;'),
    ],
    # The pointer members are 32 bits (tools/x64rewrite.py). What follows says so where the code takes their
    # address in a way the generated fixes (x64/ptr32_fixes.py) do not cover.
    # BeginReadFromPath keeps the address of the member it reads the file into, and writes it when the read is done
    'JSRF/Files/FileManager.hpp': [
        ('BOOL BeginReadFromPath(char * filePath, void ** buf);', 'BOOL BeginReadFromPath(char * filePath, void * __ptr32 * buf);'),
    ],
    'JSRF/Files/FileTypeReaders.cpp': [
        ('BOOL FileManager::BeginReadFromPath(char * filePath, void ** buf) {',
         'BOOL FileManager::BeginReadFromPath(char * filePath, void * __ptr32 * buf) {'),
        # the size of a file read from the cache too, which a talk's file is read by (HostTalkEventLanguage)
        ('					readSize = GetFileSize(file, NULL);\n', '					readSize = this->fileSize = GetFileSize(file, NULL);\n'),
    ],
    # the lock event is made into a native pointer, then kept in the member
    'MUSASHI/CAlertableThread.cpp': [
        ('			hr = MakeNamedEvent(0, 1, 1, 0, (void * *)&this->lock, NULL);',
         '			void * lockOut = NULL;\n			hr = MakeNamedEvent(0, 1, 1, 0, &lockOut, NULL);\n			this->lock = (CEventGroup *)lockOut;'),
        ('					SafeRelease((void * *)&this->lock);', '					SafeRelease(&lockOut);\n					this->lock = NULL;'),
    ],
    # the entries compared are 32-bit pointers
    # The collision manager's buffers of a frame (what each query found of the stage, the rails and the objects, and
    # what each collider met of the others) are the original's for four players, and nothing stops at their ends. Twenty
    # players on the start line of an online race met each other more than the thousand times the colliders' results
    # have room for, and the rest was written over the heap's next block, the action manager: the crash of 0.9.4's
    # races (a pointer of the action table that was half a float). Eight times the room, thirty-two for the colliders',
    # and counts that stop at the last place (CSysColiManager.hpp's ColiCount).
    'JSRF/Stage/CSysColiManager.hpp': [
        ('\n\tUINT                         stageResultCnt;               // 0x38\n', '\n\tColiCount<12000> stageResultCnt;               // 0x38\n'),
        ('\n\tUINT                         stageGrindPathResultCnt;      // 0x3C\n', '\n\tColiCount<4800> stageGrindPathResultCnt;      // 0x3C\n'),
        ('\n\tUINT                         objectResultCnt;              // 0x40\n', '\n\tColiCount<4800> objectResultCnt;              // 0x40\n'),
        ('\n\tUINT                         objectGrindPathResultCnt;     // 0x44\n', '\n\tColiCount<4800> objectGrindPathResultCnt;     // 0x44\n'),
        ('\n\tUINT                         colliderResultCnt;            // 0x58\n', '\n\tColiCount<32000> colliderResultCnt;            // 0x58\n'),
        ('\n\tUINT                         stageTraceCnt;                // 0x60\n', '\n\tColiCount<4800> stageTraceCnt;                // 0x60\n'),
        ('\n\tUINT                         grindPathTraceCnt;            // 0x64\n', '\n\tColiCount<4800> grindPathTraceCnt;            // 0x64\n'),
        ('\n\tUINT                         objectTraceCnt;               // 0x68\n', '\n\tColiCount<4800> objectTraceCnt;               // 0x68\n'),
        ('\n\tUINT                         objectGrindPathTraceCnt;      // 0x6C\n', '\n\tColiCount<4800> objectGrindPathTraceCnt;      // 0x6C\n'),
        ('struct CSysColiManager {\n', "// The count of what is in one of the manager's buffers of a frame, which stops at the buffer's last place: what is found\n// past it takes that place again, and nothing is written past the end (the port's: see x64/edits.py)\ntemplate <unsigned MOST> struct ColiCount {\n\tUINT n;\n\toperator UINT() const { return n; }\n\tColiCount & operator=(UINT value) { n = value; return *this; }\n\tvoid operator++(int) { if (n < MOST - 1) n++; }\n};\n\nstruct CSysColiManager {\n"),
    ],
    'JSRF/Stage/CSysColiManager.cpp': [
        ('new StageCollisionQueryResult[1500]', 'new StageCollisionQueryResult[12000]'),
        ('new ObjectCollisionTriangle[600]', 'new ObjectCollisionTriangle[4800]'),
        ('new ObjectGrindPathEntry[600]', 'new ObjectGrindPathEntry[4800]'),
        ('new SegmentStageHit[600]', 'new SegmentStageHit[4800]'),
        ('new GrindPathHit[600]', 'new GrindPathHit[4800]'),
        ('new SegmentObjectHit[600]', 'new SegmentObjectHit[4800]'),
        ('new ObjectGrindPathHit[600]', 'new ObjectGrindPathHit[4800]'),
        ('new ColliderResult[1000]', 'new ColliderResult[32000]'),
        # the update rate: registration and collider offsets for classes that run every tick
        ('void CSysColiManager::registerStageCollisions(CollisionsEntry * ent) {\n',
         'void CSysColiManager::registerStageCollisions(CollisionsEntry * ent) {\n\tif (!g_tick60) return;   // registered on the 60 Hz frames, kept between them (Core/TickRate.hpp)\n'),
        ('void CSysColiManager::registerStageGrindPath(GrindPathEntry * ent) {\n',
         'void CSysColiManager::registerStageGrindPath(GrindPathEntry * ent) {\n\tif (!g_tick60) return;   // registered on the 60 Hz frames, kept between them (Core/TickRate.hpp)\n'),
        ('void CSysColiManager::registerObjectCollisions(ObjectCollisionEntry * ent) {\n',
         'void CSysColiManager::registerObjectCollisions(ObjectCollisionEntry * ent) {\n\tif (!g_tick60) return;   // registered on the 60 Hz frames, kept between them (Core/TickRate.hpp)\n'),
        ('#include "CSysColiManager.hpp"\n',
         '#include "CSysColiManager.hpp"\n#include "../Core/TickRate.hpp"\n'),
        ('\t\tvDiff(&u->offset, (D3DVECTOR *)u, &previous);\n',
         '\t\tvDiff(&u->offset, (D3DVECTOR *)u, &previous);\n\t\tif (g_colliderStep != 1.0f) u->offset.x /= g_colliderStep, u->offset.y /= g_colliderStep, u->offset.z /= g_colliderStep;   // frame units (Core/TickRate.hpp)\n'),
        ('\t\tvDiff(&u->offset, &u->from, &previous);\n',
         '\t\tvDiff(&u->offset, &u->from, &previous);\n\t\tif (g_colliderStep != 1.0f) u->offset.x /= g_colliderStep, u->offset.y /= g_colliderStep, u->offset.z /= g_colliderStep;   // frame units (Core/TickRate.hpp)\n'),
        # The original's defect in TraceSweptSphere, where the sweep goes through a triangle: the end of the sweep that
        # is behind the plane was to give the depth, and the test read the bytes of the pointer `to` and of what the
        # stack held after it in place of the point. That is another number in every machine and every run, and a
        # player pushed through a wall was moved by it. The point, as it was meant.
        ('						vDiff(&delta, (D3DVECTOR *)&to, &hit);\n						if (vDot(&delta, (D3DVECTOR *)&plane->normal) < 0.0f) {\n							depths[0] = dTo + radius;\n						} else {\n							depths[0] = dFrom + radius;\n						}\n						goto stageHit;',
         '						vDiff(&delta, to, &hit);\n						if (vDot(&delta, (D3DVECTOR *)&plane->normal) < 0.0f) {\n							depths[0] = dTo + radius;\n						} else {\n							depths[0] = dFrom + radius;\n						}\n						goto stageHit;'),
        ('						vDiff(&delta, (D3DVECTOR *)&to, &hit);\n						if (vDot(&delta, (D3DVECTOR *)&plane->normal) < 0.0f) {\n							depths[0] = dTo + radius;\n						} else {\n							depths[0] = dFrom + radius;\n						}\n						goto objectHit;',
         '						vDiff(&delta, to, &hit);\n						if (vDot(&delta, (D3DVECTOR *)&plane->normal) < 0.0f) {\n							depths[0] = dTo + radius;\n						} else {\n							depths[0] = dFrom + radius;\n						}\n						goto objectHit;'),
        ('inline BOOL SameEntries(GrindPath * * a, GrindPath * * b, UINT count) {',
         'inline BOOL SameEntries(GrindPath * __ptr32 * a, GrindPath * __ptr32 * b, UINT count) {'),
    ],
    # the matrix slot is a native float * (g_lpMatrixStackHead): a 32-bit view of it reads and writes it whole,
    # its upper half being zero below 2 GB
    'MUSASHI/DeviceLights.cpp': [
        ('	g_worldMatrixPtr = this->m_lplpMMatrixCurrentMatrix;', '	g_worldMatrixPtr = (float * *)this->m_lplpMMatrixCurrentMatrix;'),
        # the draw distance (src/JSRF/Core/DrawDistance.hpp): the far plane, of the picture and of the visibility tests
        ('#include "fold_DeviceLights.h"\n', '#include "fold_DeviceLights.h"\n#include "../JSRF/Core/DrawDistance.hpp"\n'),
        # (a draw distance below the original's is for the cameras of the world, whose far plane is 5000 all: the loading
        # screen's sees from 1000 to 1300 and has its picture at 1200, which was cut off, and the menus' are of 4000)
        ('	this->nearZ = nearZ;\n	this->fieldOfView = angle;', '	if (DrawFarScale() > 1.0f || farZ == 5000.0f) farZ *= DrawFarScale();\n	this->nearZ = nearZ;\n	this->fieldOfView = angle;'),
    ],
    'JSRF/Files/EventFiles.cpp': [
        ('	if (info->lookModelCnts[kind] > 0) {\n		Progress ** models;', '	if (info->lookModelCnts[kind] > 0) {\n		Progress * __ptr32 * models;'),
    ],
    # Past the last logo (logoIndex 5, while the opening hands over) no case sets the buffer: the original then
    # draws what the slot held from the frame before, the legal screen's, which here it does on purpose.
    'JSRF/Menu/Opening.cpp': [
        # the legal screen ("Graffiti is art") goes at any button from its first frame; the disc's, at A or start alone
        # and only once it has been up for seven seconds
        ('''	case 12:
		if (getSomeUnknownAllocated_0x6Field()) {''', '''	case 12:
		if (AnyButtonPressed()) {
			this->logoDisplayState = 14;
			SetFadeEndColour(0xFF000000, 1.0f / 30.0f);
		} else if (getSomeUnknownAllocated_0x6Field()) {'''),
        ('''		} else if (this->logoSustainedFramecount > 420 && this->skipAttempted != 0) {
			this->logoDisplayState = 14;
			SetFadeEndColour(0xFF000000, 0.008333334f);''', '''		} else if (AnyButtonPressed()) {
			this->logoDisplayState = 14;
			SetFadeEndColour(0xFF000000, 1.0f / 30.0f);'''),
        ('// Address: 0x0007E6A0\n// Status: matching\nOpening::Opening(', '''static BOOL AnyButtonPressed() {   // port
	return ((g_inputs[0].pressedButtonMask | g_inputs[1].pressedButtonMask | g_inputs[2].pressedButtonMask | g_inputs[3].pressedButtonMask) & 0xFFF) != 0;
}

// Address: 0x0007E6A0
// Status: matching
Opening::Opening('''),
        ('	const void * logoBuf;\n	switch (logoIndex) {', '	const void * logoBuf = legalLogoBufs[this->language];\n	switch (logoIndex) {'),
        # the port's card (src/JSRF/Menu/PortCredits.cpp) between the last logo and the legal screen, states 100 (half
        # a second in, four shown) and 101 (half a second out); any button ends it
        ('int getSomeUnknownAllocated_0x6Field();\n', 'int getSomeUnknownAllocated_0x6Field();\nextern "C" int HostPortCredits(void);   // host/window.cpp\nvoid PortCreditsDraw();   // PortCredits.cpp\n'),
        ('''			this->logoDisplayState = this->logoDisplayState + 1;
			SetFadeEndColour(0, 0.008333334f);
''', '''			this->logoDisplayState = this->logoDisplayState + 1;
			if (this->logoDisplayState == 12 && HostPortCredits()) {
				this->logoDisplayState = 100;
				this->logoSustainedFramecount = 0;
				this->skipAttempted = 0;
				SetFadeEndColour(0, 1.0f / 30.0f);
				break;
			}
			SetFadeEndColour(0, 0.008333334f);
'''),
        ('''	case 15:
		this->SetDelete(this);''', '''	case 100:
		if (++this->logoSustainedFramecount > 270 || ((g_inputs[0].pressedButtonMask | g_inputs[1].pressedButtonMask |
			g_inputs[2].pressedButtonMask | g_inputs[3].pressedButtonMask) & 0xFFF)) {
			this->logoDisplayState = 101;
			SetFadeEndColour(0xFF000000, 1.0f / 30.0f);
		}
		break;
	case 101:
		if (getSomeUnknownAllocated_0x6Field()) {
			this->logoDisplayState = 12;
			this->skipAttempted = 0;
			SetFadeEndColour(0, 0.008333334f);
		}
		break;
	case 15:
		this->SetDelete(this);'''),
        ('''	int texKey = this->creditsTexKey;
''', '''	if (this->logoDisplayState >= 100) {
		g_pMGameGLInterface->setClearColour(0xFF000000);
		g_pMGameGLInterface->clear(0xF0);
		PortCreditsDraw();
		return;
	}
	int texKey = this->creditsTexKey;
'''),
    ],
    # the PlayStation's four symbols, the codes 1 to 4 (src/JSRF/Menu/MenuKeys.cpp), in the four cells behind the
    # last letter of the font's second page, where host/textures.cpp draws them
    'JSRF/data_001F8640.cpp': [
        ('FontWidth g_latinWidths[156] = {', 'FontWidth g_latinWidths[160] = {'),
        ('	{ 0xfc, 0x9c, -1, -1 }\n', '	{ 0xfc, 0x9c, -1, -1 },\n	{ 1, 0x9d, -1, -1 },\n	{ 2, 0x9e, -1, -1 },\n	{ 3, 0x9f, -1, -1 },\n	{ 4, 0xa0, -1, -1 }\n'),
    ],
    # the mesh slot is a file entry's first word, a 32-bit pointer
    'JSRF/Core/CBatchBuffer.hpp': [
        ('MeshDescription ** meshSlot', 'MeshDescription * __ptr32 * meshSlot'),
    ],
    'JSRF/Core/CBatchBuffer.cpp': [
        ('MeshDescription ** meshSlot', 'MeshDescription * __ptr32 * meshSlot'),
    ],
    'JSRF/Files/FileManager.cpp': [
        ('(MeshDescription **)&mesh->first);', '(MeshDescription * __ptr32 *)&mesh->first);'),
    ],
    'MUSASHI/Thread.cpp': [('			hr = MakeEvent(1, 1, &this->doneEvent, NULL);', '			hr = MakeEvent(1, 1, OUTP() * &this->doneEvent, NULL);')],
    'JSRF/Effect/SkinShaders.cpp': [('		source->CreateList(modelCount, 1, device);', '		source->CreateList(modelCount, 1, OUTP() * device);')],

    # The draw distance (src/JSRF/Core/DrawDistance.hpp): every distance past which something is left out or faded,
    # times DrawScale(), 1 as on the Xbox. The far plane is MUSASHI/DeviceLights.cpp's above (DrawFarScale), fog
    # host/device.cpp's.
    # What decides by distance in play (an enemy off screen, 0x1000000; an effect sequence at rest past 300) is left.
    # The stage's visibility regions (what can be seen from where, not a distance): the stage's lists, made for the
    # original's reach and wrong in places even at it, are drawn as they are, with what is in sight and not in them (MarkSeen); the game's
    # logic keeps to the lists (g_regionsInSight, for a stage car's collision and sound); with the camera in no region (an
    # event shot from far away shows no stage), none, as the original
    # The box regions' hits of a frame, every region's one after another in one buffer: the original's has room for 100
    # and nothing stops at its end (four players never came near it). An online race's start line has its player and the
    # game's own racers, up to 28 more, in every region there at once, and a hit past the end would be written into the
    # heap's next block. Room for 4096, and none written past that.
    'JSRF/Stage/CSysBoxRegionManager.hpp': [('operator new(sizeof(AreaHit) * 100)', 'operator new(sizeof(AreaHit) * 4096)')],
    'JSRF/Stage/CSysBoxRegionManager.cpp': [
        ('\t\t\tif (i < region->count) {\n\t\t\t\tregion->hits[region->hitCount].kind', '\t\t\tif (i < region->count && this->used < 4096) {\n\t\t\t\tregion->hits[region->hitCount].kind'),
    ],
    'JSRF/Files/StageBin.cpp': [
        ('#include <string.h>\n', '#include <string.h>\nvoid NetDoorsModel(struct StageBin * stage, struct ProgressNode * node, const void * textures);   // JSRF/Mission/NetDoors.cpp\nvoid NetDoorsHalls(struct StageBin * stage);\nvoid NetDoorsStageGone(struct StageBin * stage);\n#include "../Core/DrawDistance.hpp"\nunsigned g_regionsInSight[8];\nextern "C" void HostBackdrop(int on);\nextern "C" int HostFreeCam(void);\n'),
        # the parks' way out (JSRF/Mission/NetDoors.cpp): cut as the models are loaded, drawn after them
        ('\t\t\t\tif (mode != 0) {\n\t\t\t\t\tthis->models[model].progress->Create(',
         '\t\t\t\tNetDoorsModel(this, node, this->models[model].textures);\n\t\t\t\tif (mode != 0) {\n\t\t\t\t\tthis->models[model].progress->Create('),
        ('\tif (g_specularEnable != FALSE) {\n\t\tg_specularEnable = FALSE;\n\t\tg_pMGameGLInterface->setSpecularEnable(FALSE);\n\t}\n}\n\n// Address: 0x0006B8F0',
         '\tNetDoorsHalls(this);\n\tif (g_specularEnable != FALSE) {\n\t\tg_specularEnable = FALSE;\n\t\tg_pMGameGLInterface->setSpecularEnable(FALSE);\n\t}\n}\n\n// Address: 0x0006B8F0'),
        ('\tif (this->models != NULL) {\n\t\toperator delete(this->models);',
         '\tNetDoorsStageGone(this);\n\tif (this->models != NULL) {\n\t\toperator delete(this->models);'),
        # every region that some list shows marked for the free camera, which goes where no region
        # is (the original then shows nothing of the stage)
        ('void CStageRegions::UpdateVisibleRegions(D3DVECTOR * position) {\n',
         'static void MarkAll(CStageRegions * regions) {\n'
         '\tfor (UINT r = 0; r < regions->visuals->count; r++)\n'
         '\t\tfor (UINT n = 0; n < ((StageVisual *)regions->visuals->regions.p)[r].visibleCount; n++) {\n'
         '\t\t\tUINT seen = ((UINT *)((StageVisual *)regions->visuals->regions.p)[r].visible.p)[n];\n'
         '\t\t\tregions->visible[seen >> 5] |= 1 << (seen & 0x1F);\n'
         '\t\t}\n'
         '}\n'
         '// What is in sight from region r and not in its list (tools/seen.cpp)\n'
         'static const struct { unsigned char regions; unsigned short listed; unsigned char from, seen; } s_seen[] = {\n'
         '#include "SeenRegions.inc"\n'
         '};\n'
         'static void MarkSeen(CStageRegions * regions, UINT r) {\n'
         '\tUINT listed = 0;\n'
         '\tfor (UINT n = 0; n < regions->visuals->count; n++) listed += ((StageVisual *)regions->visuals->regions.p)[n].visibleCount;\n'
         '\tfor (UINT k = 0; k < sizeof s_seen / sizeof *s_seen; k++)\n'
         '\t\tif (s_seen[k].from == r && s_seen[k].regions == regions->visuals->count && s_seen[k].listed == listed)\n'
         '\t\t\tregions->visible[s_seen[k].seen >> 5] |= 1 << (s_seen[k].seen & 0x1F);\n'
         '}\n'
         'void CStageRegions::UpdateVisibleRegions(D3DVECTOR * position) {\n'),
        ('\t\t\t}\n\t\t}\n\t}\n}\n\n#define REGIONS(visuals)', '\t\t\t}\n\t\t}\n\t}\n\tif (HostFreeCam()) MarkAll(this);\n}\n\n#define REGIONS(visuals)'),
        ('\t\tthis->visible[b] = 0;\n', '\t\tthis->visible[b] = 0;\n\t\tg_regionsInSight[b] = 0;\n'),
        ('\t\t\t\t\tthis->visible[id >> 5] |= 1 << (id & 0x1F);\n\t\t\t\t}\n\t\t\t\treturn;\n',
         '\t\t\t\t\tthis->visible[id >> 5] |= 1 << (id & 0x1F);\n\t\t\t\t}\n'
         '\t\t\t\tfor (int b = 0; b < 8; b++) g_regionsInSight[b] = this->visible[b];\n'
         '\t\t\t\tMarkSeen(this, i);\n'
         '\t\t\t\tif (HostFreeCam()) MarkAll(this);\n'
         '\t\t\t\treturn;\n'),
        # the sky and the skyline, which hide nothing of a stage drawn farther than they are (host/device.cpp)
        ('\tfor (k = 0; k < 5; k++) {\n\t\tif (this->progresses[this->animGroup][k] != NULL) {\n',
         '\tHostBackdrop(1);\n\tfor (k = 0; k < 5; k++) {\n\t\tif (this->progresses[this->animGroup][k] != NULL) {\n'),
        ('this->animFrames[this->animGroup][k]);\n\t\t}\n\t}\n\tPopMatrix();\n',
         'this->animFrames[this->animGroup][k]);\n\t\t}\n\t}\n\tHostBackdrop(0);\n\tPopMatrix();\n'),
    ],
    # stage objects, cars, doors, shards, sparks: whole to 400, faded to 500
    'JSRF/Stage/StageObjectHelpers.cpp': [
        ('#include <string.h>\n', '#include <string.h>\n#include "../Core/DrawDistance.hpp"\n'),
        ('		if (*out <= 400.0f) {', '		if (*out <= 400.0f * DrawScale()) {'),
        ('		if (*out < 500.0f) {', '		if (*out < 500.0f * DrawScale()) {'),
        ('		if (*out > 500.0f) {', '		if (*out > 500.0f * DrawScale()) {'),
        ('	float fade = 1.0f - (value - 400.0f) * 0.01f;', '	float fade = 1.0f - (value - 400.0f * DrawScale()) * (0.01f / DrawScale());'),
    ],
    # walkers, cops, enemies, birds, objective targets: their near, fade and far (the outline goes at the fade)
    'JSRF/Mission/CMissionGeometry.cpp': [
        ('#include "CMissionGeometry.hpp"\n', '#include "CMissionGeometry.hpp"\n#include "../Core/DrawDistance.hpp"\n'),
        ('	float depth = position->z;\n	if (!(depth > farLimit)',
         '	float depth = position->z;\n	nearLimit *= DrawScale();\n	fadeStart *= DrawScale();\n	farLimit *= DrawScale();\n	if (!(depth > farLimit)'),
    ],
    # pickups, graffiti souls, tapes: faded from 450 to 500
    'JSRF/Player/CPlayer.cpp': [
        ('#include "CPlayer.hpp"\n', '#include "CPlayer.hpp"\n#include "../Core/DrawDistance.hpp"\n'),
        ('	if (!(v.z > 500.0f)) {', '	if (!(v.z > 500.0f * DrawScale())) {'),
        ('			if (v.z < 450.0f) {', '			if (v.z < 450.0f * DrawScale()) {'),
        ('			*out = (500.0f - v.z) * 0.02f;', '			*out = (500.0f * DrawScale() - v.z) * (0.02f / DrawScale());'),
    ],
    # flags: faded from 300 to 400
    'JSRF/Files/CFlagListAllocated.cpp': [
        ('#include "CFlagListAllocated.hpp"\n', '#include "CFlagListAllocated.hpp"\n#include "../Core/DrawDistance.hpp"\n'),
        ('	if (!(v.z > 400.0f)) {', '	if (!(v.z > 400.0f * DrawScale())) {'),
        ('			if (v.z < 300.0f) {', '			if (v.z < 300.0f * DrawScale()) {'),
        ('			*out = (400.0f - v.z) * 0.01f;', '			*out = (400.0f * DrawScale() - v.z) * (0.01f / DrawScale());'),
    ],
    # scattered litter and the like: faded from 300 to 400
    'JSRF/Effect/ScatterEffect.cpp': [
        ('#include "CScatterEffect_MAYBE.hpp"\n', '#include "CScatterEffect_MAYBE.hpp"\n#include "../Core/DrawDistance.hpp"\n'),
        ('			object->alphaOverride = (400.0f - this->cameraDistance) * 0.01f;',
         '			object->alphaOverride = (400.0f * DrawScale() - this->cameraDistance) * (0.01f / DrawScale());'),
        ('	if (depth < 400.0f) {', '	if (depth < 400.0f * DrawScale()) {'),
        ('				if (this->cameraDistance < 300.0f) {', '				if (this->cameraDistance < 300.0f * DrawScale()) {'),
    ],
    # what their draws say of them (drawn, in sight) stays over a tick that is not drawn (g_drawFollows, TickRate.hpp)
    'JSRF/Effect/CClothStageObject.cpp': [
        ('\tthis->drawn = 0;\n\tthis->visible = 0;\n',
         '\t{ extern BOOL g_drawFollows; if (g_drawFollows) this->drawn = this->visible = 0; }\n'),
    ],
    'JSRF/Effect/CStageHitEffect.cpp': [
        ('\tthis->drawn = 0;\n\tthis->visible = 0;\n',
         '\t{ extern BOOL g_drawFollows; if (g_drawFollows) this->drawn = this->visible = 0; }\n'),
    ],
    'JSRF/Stage/CStageParentObject.cpp': [
        ('\tthis->drawn = 0;\n\tthis->visible = 0;\n',
         '\t{ extern BOOL g_drawFollows; if (g_drawFollows) this->drawn = this->visible = 0; }\n'),
    ],
    # the effect elements run and draw to 400, their second pass to 50
    'JSRF/Effect/CEffectList.cpp': [
        ('#include "CEffectList.hpp"\n', '#include "CEffectList.hpp"\n#include "../Core/DrawDistance.hpp"\n'),
        ('		if (element->cameraDistance < 400.0f) {', '		if (element->cameraDistance < 400.0f * DrawScale()) {'),
        ('		if (element->cameraDistance <= 400.0f && ', '		if (element->cameraDistance <= 400.0f * DrawScale() && '),
        ('element->cameraDistance <= 50.0f) {', 'element->cameraDistance <= 50.0f * DrawScale()) {'),
    ],
    # particles: faded from 800 to 1200
    'JSRF/Effect/CParticleSystem.cpp': [
        # the start delay counts 60 Hz frames in the draw too (g_draw60, Core/TickRate.hpp)
        ('\tint angles[4];\n\tif (this->startDelay > 0) {\n\t\tthis->startDelay--;',
         '\tint angles[4];\n\tif (this->startDelay > 0) {\n\t\t{ extern BOOL g_draw60; if (g_draw60) this->startDelay--; }'),
        ('#include "../Musashi.hpp"\n', '#include "../Musashi.hpp"\n#include "../Core/DrawDistance.hpp"\n'),
        ('	this->fadeNear = 800.0f;\n	this->fadeFar = 1200.0f;', '	this->fadeNear = 800.0f * DrawScale();\n	this->fadeFar = 1200.0f * DrawScale();'),
    ],
    # sprayers' outlines to 600 (Draw's first, then DrawEvent_MAYBE's, the one left)
    'JSRF/Graffiti/CSprayer.cpp': [
        ('#include <string.h>\n', '#include <string.h>\n#include "../Core/DrawDistance.hpp"\n'),
        ('void CSprayer::Draw(unsigned phase) {\n\tSetTranslateTransformedCoord(&this->owner->position.x);\n\tRotateY(this->owner->angles.y + 0x8000);\n'
         '\tRotateX(this->owner->angles.x);\n\tRotateZ(this->owner->angles.z);\n\tswitch (phase) {\n\tcase 0: {\n\t\tProgress * model = this->model;\n'
         '\t\tTransformVertex(&this->position4.x, &model->secondMesh->sphere.x);\n\t\tif (this->position4.z < 600.0f) {',
         'void CSprayer::Draw(unsigned phase) {\n\tSetTranslateTransformedCoord(&this->owner->position.x);\n\tRotateY(this->owner->angles.y + 0x8000);\n'
         '\tRotateX(this->owner->angles.x);\n\tRotateZ(this->owner->angles.z);\n\tswitch (phase) {\n\tcase 0: {\n\t\tProgress * model = this->model;\n'
         '\t\tTransformVertex(&this->position4.x, &model->secondMesh->sphere.x);\n\t\tif (this->position4.z < 600.0f * DrawScale()) {'),
        ('\t\tif (this->position4.z < 600.0f) {', '\t\tif (this->position4.z < 600.0f * DrawScale()) {'),
    ],
    'JSRF/Graffiti/CSprayMember.cpp': [
        ('#include <string.h>\n', '#include <string.h>\n#include "../Core/DrawDistance.hpp"\n'),
        ('void CSprayMember::DrawListDefault(unsigned phase) {\n\tswitch (phase) {\n\tcase 0: {\n\t\tProgress * model = this->model;\n'
         '\t\tmodel->Animate(this->pose, 0.0f);\n\t\tmodel->LoadMeshMatrix(0);\n'
         '\t\tTransformVertex(&this->sphere.x, &this->models[0]->secondMesh->sphere.x);\n\t\tif (this->sphere.z < 600.0f) {',
         'void CSprayMember::DrawListDefault(unsigned phase) {\n\tswitch (phase) {\n\tcase 0: {\n\t\tProgress * model = this->model;\n'
         '\t\tmodel->Animate(this->pose, 0.0f);\n\t\tmodel->LoadMeshMatrix(0);\n'
         '\t\tTransformVertex(&this->sphere.x, &this->models[0]->secondMesh->sphere.x);\n\t\tif (this->sphere.z < 600.0f * DrawScale()) {'),
        ('\t\tif (this->sphere.z < 600.0f) {', '\t\tif (this->sphere.z < 600.0f * DrawScale()) {'),
    ],
    # graffiti tags' marks spread out within 200
    'JSRF/Stage/CSysTagManager.cpp': [
        ('#include <string.h>\n', '#include <string.h>\n#include "../Core/DrawDistance.hpp"\n'),
        ('			if (view->distance < 200.0f) {', '			if (view->distance < 200.0f * DrawScale()) {'),
    ],
    'JSRF/Actor/CStageCarObject.cpp': [
        ('#include "CStageCarObject.hpp"\n', '#include "CStageCarObject.hpp"\n#include "../Core/DrawDistance.hpp"\n'
                                             'extern unsigned g_regionsInSight[8];   // JSRF/Files/StageBin.cpp\n'),
        ('					if (dist < 200.0f) {', '					if (dist < 200.0f * DrawScale()) {'),
        # its collision and sound go by the stage's own lists, as the original, whatever is drawn
        ('	case 1:\n		if (this->handle != -1 && g_stageRegions.IsRegionMarked(this->handle)) {',
         '	case 1:\n		if (this->handle != -1 && (g_regionsInSight[this->handle >> 5] >> (this->handle & 31) & 1)) {'),
    ],
    # Yoyo and NT 3000 (YoyoB) share one voice file, pv_yoyo.dat (both 0x13), counted by character: when NT 3000 goes
    # (after the chapter 7 garage) the bank goes with him and Yoyo is silent, and NT 3000 speaks with Yoyo's voice.
    # Every release has NT 3000's own, pv_yoyob.dat: it is file 57, past the table.
    'JSRF/Files/PlayerFileLoaders.cpp': [
        ('UINT g_PlayerSoundFileMap[24] = { 0xb, 0xd, 0xc, 0xe, 0x11, 0x14, 0x13, 0x13,',
         'UINT g_PlayerSoundFileMap[24] = { 0xb, 0xd, 0xc, 0xe, 0x11, 0x14, 0x13, 57,'),
        # the loops after this one use its i, as VC7's for scope lets them: clang has the standard's scope only
        ('		for (UINT i = 0; i < this->pendingCharacter->textureCount; i++) {',
         '		UINT i;\n		for (i = 0; i < this->pendingCharacter->textureCount; i++) {'),
        # readPlayer lets a .dat go and keeps its address (readCurrentPlayer clears it). When the character's sounds are
        # there already nothing is read into it after, and the next character let go (freePlayer) frees the address again,
        # whoever has it by then: the mission file of the stage one skates into, online, where others' characters are
        # read all the time (a crash in PickupList, or a loading that never ended).
        ('		VirtualFree(this->currentPlayerTempFileBuf, 0, MEM_RELEASE);\n		this->nextCurrentCharReadSwitch = eREADPLAYERPROGRESS_READPCMN;',
         '		VirtualFree(this->currentPlayerTempFileBuf, 0, MEM_RELEASE);\n		this->currentPlayerTempFileBuf = NULL;\n		this->nextCurrentCharReadSwitch = eREADPLAYERPROGRESS_READPCMN;'),
        # a .dat with more than ten textures wrote past textureKeys, into textureCount and then anywhere
        ('								character->textureKeys[character->textureCount++] = g_textureSlots.ParseTexture(data);',
         '								if (character->textureCount < 10) character->textureKeys[character->textureCount++] = g_textureSlots.ParseTexture(data);'),
        # another player's own model loads as character | k << 16 from A:\$net\k (no Z: cache); plain ids never match it
        ('		wsprintf(pathBuf, "D:\\\\Media\\\\Player\\\\%s.bin", g_pczPlayerFileNameMap[this->characterId & 0xFF]);',
         '		if (this->characterId >> 16) wsprintf(pathBuf, "A:\\\\$net\\\\%u\\\\%s.bin", this->characterId >> 16, g_pczPlayerFileNameMap[this->characterId & 0xFF]);\n'
         '		else wsprintf(pathBuf, "D:\\\\Media\\\\Player\\\\%s.bin", g_pczPlayerFileNameMap[this->characterId & 0xFF]);'),
        ('		wsprintf(pathBuf, "D:\\\\Media\\\\Player\\\\%s.dat", g_pczPlayerFileNameMap[this->characterId & 0xFF]);',
         '		if (this->characterId >> 16) wsprintf(pathBuf, "A:\\\\$net\\\\%u\\\\%s.dat", this->characterId >> 16, g_pczPlayerFileNameMap[this->characterId & 0xFF]);\n'
         '		else wsprintf(pathBuf, "D:\\\\Media\\\\Player\\\\%s.dat", g_pczPlayerFileNameMap[this->characterId & 0xFF]);'),
        ('		if ((ch->charId & 0xFF) == id) {', '		if (ch->charId < 0x10000 && (ch->charId & 0xFF) == id) {'),
    ],
    'JSRF/Files/FileManagerPlayerGet.cpp': [
        ('		if ((ch->charId & 0xFF) == id && ch->current == 0) {', '		if (ch->charId < 0x10000 && (ch->charId & 0xFF) == id && ch->current == 0) {'),
    ],
    # CRI's shared header declares these three with other parameter types than their definitions have, which MSVC's C
    # lets pass and clang does not: the unit that defines one does not see the header's declaration of it.
    'CRI/adx_sjd.c': [('#include "cri_ext.h"', '#define ADXSJD_Destroy ADXSJD_Destroy_declared\n#include "cri_ext.h"\n#undef ADXSJD_Destroy')],
    'CRI/lsc.c': [('#include "cri_lsc.h"', '#define LSC_Destroy LSC_Destroy_declared\n#include "cri_lsc.h"\n#undef LSC_Destroy')],
    'CRI/mw_rna.c': [('#include "cri_ext.h"', '#define mwRnaSetupSnd mwRnaSetupSnd_declared\n#include "cri_ext.h"\n#undef mwRnaSetupSnd')],
    # The chunk lists' heads are native pointers and a chunk's next is a 32-bit one, so one pointer cannot walk
    # both as the Xbox's `SJUNI_CK **link` does: through a next it would read and write eight bytes, the chunk's
    # data pointer among them. The walk keeps the last chunk instead and appends after it.
    'CRI/sj_uni.c': [
        ('	for (link = &sj->list[id]; *link != 0; link = &(*link)->next)\n		last = *link;',
         '	for (node = sj->list[id]; node != 0; node = node->next)\n		last = node;\n	link = 0;'),
        ('			*link = node;', '			if (last != 0)\n				last->next = node;\n			else\n				sj->list[id] = node;'),
    ],
    # SJUNI's vtable with the text ahead of it: the functions' addresses as 32-bit pointers, which both compilers
    # put in static data (an address cast to an integer of 32 bits is no constant to clang)
    'CRI/mw_snd.c': [
        ('unsigned long sjuni_class_MAYBE[16] = {\n	0x4b52414d, 0x63736c3a, 0x6a626f5f, 0, 0, 0, 0, (unsigned long)SJUNI_Destroy,\n'
         '	(unsigned long)SJUNI_GetUuid, (unsigned long)SJUNI_Reset, (unsigned long)SJUNI_GetChunk, (unsigned long)SJUNI_UngetChunk, (unsigned long)SJUNI_PutChunk, (unsigned long)SJUNI_GetNumData, (unsigned long)SJUNI_IsGetChunk, (unsigned long)SJUNI_EntryErrFunc\n',
         '#define P32V (void * __ptr32)\n'
         'void * __ptr32 sjuni_class_MAYBE[16] = {\n	P32V 0x4b52414d, P32V 0x63736c3a, P32V 0x6a626f5f, 0, 0, 0, 0, P32V SJUNI_Destroy,\n'
         '	P32V SJUNI_GetUuid, P32V SJUNI_Reset, P32V SJUNI_GetChunk, P32V SJUNI_UngetChunk, P32V SJUNI_PutChunk, P32V SJUNI_GetNumData, P32V SJUNI_IsGetChunk, P32V SJUNI_EntryErrFunc\n'),
    ],
    # Bank 57 is the port's own (Yoyo's second voice bank, g_PlayerSoundFileMap above): the table of the banks' records
    # has 57 entries, and its 58th was whatever the compiler put behind it, g_highBankRecords with MSVC and something
    # else with clang. Bank 57 has the records the banks above 100 have, by name.
    'JSRF/Sound/SoundBankPlay.cpp': [
        ('		if ((g_bankRecordTables[id][index].flags & 0x10000) == 0) {',
         '		if (((id < 57 ? g_bankRecordTables[id] : g_highBankRecords)[index].flags & 0x10000) == 0) {'),
    ],
    # The font's formatted print took its arguments as the bytes after its last named parameter, which is where the
    # Xbox's calling convention puts them and no other does.
    # With all 500 slots taken a new texture gets slot 500: it is none, not one past the table
    'JSRF/Core/CTextureSlots.cpp': [
        ('			return node->slot;', '			return node->slot < 500 ? node->slot : -1;'),
        ('				this->slotUsed[node->slot] = FALSE;\n				g_pMGameGLInterface->freeOneOrAllOfSomeTextureArray(node->slot);',
         '				if (node->slot < 500) {\n					this->slotUsed[node->slot] = FALSE;\n					g_pMGameGLInterface->freeOneOrAllOfSomeTextureArray(node->slot);\n				}'),
    ],
    'MUSASHI/MGameGL.cpp': [
        ('	wvsprintfA(g_buf, fmt, (char *)((&fmt) + 1));',
         '	va_list arguments;\n	va_start(arguments, fmt);\n	wvsprintfA(g_buf, fmt, arguments);\n	va_end(arguments);'),
        # a model part naming a material its node doesn't have gets handle -1: it gets a spare slot instead of the
        # memory before the table (mods do this)
        ('int __stdcall CMGameGL::setMaterial(UINT index) {',
         'static MaterialSlot s_spareMaterial;\n'
         'static MaterialSlot * Slot(UINT index) { return index < g_materialSlotCount ? &g_materialSlots[index] : &s_spareMaterial; }\n'
         'int __stdcall CMGameGL::setMaterial(UINT index) {'),
        ('	g_material = &g_materialSlots[index].material;\n	D3DDevice_SetMaterial(&g_materialSlots[index].material);',
         '	g_material = &Slot(index)->material;\n	D3DDevice_SetMaterial(&Slot(index)->material);'),
        ('	MaterialSlot * slot = &g_materialSlots[index];', '	MaterialSlot * slot = Slot(index);'),
        ('	D3DMATERIAL8 * m = &g_materialSlots[index].material;', '	D3DMATERIAL8 * m = &Slot(index)->material;'),
    ],
    'JSRF/Sound/TrtSoundXbox.cpp': [
        ('		this->entries = g_bankRecordTables[id];',
         '		this->entries = id < 57 ? g_bankRecordTables[id] : g_highBankRecords;'),
        ('\twsprintf(g_soundEffectFilepathBuf, "%s%s", g_soundEffectDir, g_pczSoundEffectFilenames[language][id]);',
         '\twsprintf(g_soundEffectFilepathBuf, "%s%s", g_soundEffectDir, id == 57 ? "pv_yoyob.dat" : g_pczSoundEffectFilenames[language][id]);'),
    ],
    # The update rate (docs/tickrate-audit, finding 5): what these advance in their draw, once a drawn frame on the Xbox,
    # is drawn every tick here. An animation's frame takes the share of a 60 Hz frame since the last draw (g_drawStep),
    # a count or a pulse of whole steps moves on the first draw of each 60 Hz frame alone (g_draw60); Core/TickRate.hpp.
    # the gangs of the online world (Hud/GangWar.cpp, Graffiti/NetGraffiti.cpp): the board's cells and the gang's name in
    # the graffiti menu, where the other gangs' graffiti are not to be picked
    'JSRF/Graffiti/CGraffitiEditor.cpp': [
        # the keyboard's arrows and WASD are the D-pad here (host/input.cpp's HostCrossMenu)
        ('void CGraffitiEditor::Exec0Default() {\n', 'extern "C" void HostCrossMenu(void);\nvoid CGraffitiEditor::Exec0Default() {\n\tHostCrossMenu();\n'),
        ('\tstate = this->state;\n\tif (state == 3 || state == 0xC || state == 0x12 || state == 0x10 || state == 0x11 || state == 4) {',
         '\tstate = this->state;\n\textern void NetGangMenu(CGraffitiMenu * menu, BOOL board);\n\tif (menu->padState == 0 && state == 2) NetGangMenu(menu, FALSE);\n'
         '\tif (menu->padState == 0 && state == 3) NetGangMenu(menu, TRUE);\n'
         '\tif (state == 3 || state == 0xC || state == 0x12 || state == 0x10 || state == 0x11 || state == 4) {'),
        ('\t\t\tif (!g_SaveData.GetSoulCollectedByType((eTAGTYPE)menu->tagType, menu->tagIndex)) {\n',
         '\t\t\textern BOOL NetGraffitiLocked(int tag);\n'
         '\t\t\textern void NetGraffitiBuy(int tag);\n'
         '\t\t\tif (NetGraffitiLocked(menu->tagType * 28 + menu->tagIndex)) NetGraffitiBuy(menu->tagType * 28 + menu->tagIndex);\n'
         '\t\t\tif (!g_SaveData.GetSoulCollectedByType((eTAGTYPE)menu->tagType, menu->tagIndex) || NetGraffitiLocked(menu->tagType * 28 + menu->tagIndex)) {\n'),
    ],
    'JSRF/Graffiti/GraffitiListModels.cpp': [
        ('g_listMotion2Frame += 1.0f;',
         '{ extern float g_drawStep; g_listMotion2Frame += g_drawStep; }'),
        ('g_firstPointerFrame += 1.0f;',
         '{ extern float g_drawStep; g_firstPointerFrame += g_drawStep; }'),
        ('g_secondPointerFrame += 1.0f;',
         '{ extern float g_drawStep; g_secondPointerFrame += g_drawStep; }'),
        ('\tif (g_cursorPulseFalling == FALSE) {',
         '\textern BOOL g_draw60;\n\tif (!g_draw60) {\n\t} else if (g_cursorPulseFalling == FALSE) {'),
    ],
    'JSRF/Graffiti/GraffitiMenu.cpp': [
        ('g_wallMotionFrame += 1.0f;',
         '{ extern float g_drawStep; g_wallMotionFrame += g_drawStep; }'),
    ],
    'JSRF/Graffiti/GraffitiMenuTypes.cpp': [
        ('g_cursorMotionFrame_MAYBE += 1.0f;',
         '{ extern float g_drawStep; g_cursorMotionFrame_MAYBE += g_drawStep; }'),
        ('menu->scroll += 1.0f;',
         '{ extern float g_drawStep; menu->scroll += g_drawStep; }'),
        ('\tif (g_pulseRising == 0) {',
         '\textern BOOL g_draw60;\n\tif (!g_draw60) {\n\t} else if (g_pulseRising == 0) {'),
    ],
    'JSRF/Graffiti/GraffitiTagEdit.cpp': [
        ('\tif (g_cursorBlinkFalling == 0) {',
         '\textern BOOL g_draw60;\n\tif (!g_draw60) {\n\t} else if (g_cursorBlinkFalling == 0) {'),
        ('\tg_cursorBlinkFrame = (g_cursorBlinkFrame + 1) & 0x3F;',
         '\tg_cursorBlinkFrame = (g_cursorBlinkFrame + (g_draw60 ? 1 : 0)) & 0x3F;'),
    ],
    'JSRF/Graffiti/GraffitiMenuEditor.cpp': [
        ('\tUINT t = (this->blink + 1) & 0x1F;\n\tthis->blink = t;\n\tif (t == 0x10) {',
         '\textern BOOL g_draw60;\n\tUINT t = (this->blink + (g_draw60 ? 1 : 0)) & 0x1F;\n\tthis->blink = t;\n\tif (t == 0x10 && g_draw60) {'),
    ],
    'JSRF/Graffiti/ColourPicker.cpp': [
        ('\tif (++this->pickerBlink > 0x24) {',
         '\textern BOOL g_draw60;\n\tif (g_draw60 && ++this->pickerBlink > 0x24) {'),
    ],
    'JSRF/Menu/VersusModeSelect.cpp': [
        # the labels of the language chosen, from a European disc's executable (src/JSRF/Files/Europe.cpp): these
        # tables are the function's statics, so they are handed over where they are used
        ('kindLabels[this->kind + g_Language.Get() * 2]', 'EuropeFlat(EUROPE_kindLabels, kindLabels)[this->kind + g_Language.Get() * 2]'),
        ('choiceLabels[g_Language.Get() * 5 + this->choice]', 'EuropeFlat(EUROPE_choiceLabels, choiceLabels)[g_Language.Get() * 5 + this->choice]'),
        ('stageLabels[g_Language.Get() * 9 + this->stage]', 'EuropeFlat(EUROPE_stageLabels, stageLabels)[g_Language.Get() * 9 + this->stage]'),
        ('playerCountLabels[g_Language.Get() * 2 + 1]', 'EuropeFlat(EUROPE_playerCountLabels, playerCountLabels)[g_Language.Get() * 2 + 1]'),
        ('backLabels[g_Language.Get()]', 'EuropeFlat(EUROPE_backLabels, backLabels)[g_Language.Get()]'),
        ('\tstatic VsModeLabel noticeLines[9] = {', '\tstatic VsModeLabel noticeLinesUsa[9] = {'),
        ('\t\tfor (int i = 0; noticeLines[i].language != -1; i++) {',
         '\t\tVsModeLabel * noticeLines = (VsModeLabel *)EuropeLabels(EUROPE_noticeLines, noticeLinesUsa);\n'
         '\t\tfor (int i = 0; noticeLines[i].language != -1; i++) {'),
        ('\t\tthis->frame += 0.5f;',
         '\t\t{ extern float g_drawStep; this->frame += 0.5f * g_drawStep; }'),
        ('\t\tif (this->fadingOut != 0) {\n\t\t\tif (this->fadeAlpha > 8) {',
         '\t\textern BOOL g_draw60;\n\t\tif (!g_draw60) {\n\t\t} else if (this->fadingOut != 0) {\n\t\t\tif (this->fadeAlpha > 8) {'),
    ],
    'JSRF/Mission/CGizaProgress_MAYBE.cpp': [
        ('\t\tthis->frame++;\n\t\tif (this->frame >= 3) {',
         '\t\t{ extern BOOL g_draw60; if (g_draw60) this->frame++; }\n\t\tif (this->frame >= 3) {'),
    ],
    'JSRF/Effect/CRibbon.cpp': [
        ('\t\t\tg_pMGameGLInterface->SetBlendFunc(0x302, 0x303);\n\t\t\taddModOrClamp(this->animation, &this->frame, 0.5f, FALSE);',
         '\t\t\tg_pMGameGLInterface->SetBlendFunc(0x302, 0x303);\n\t\t\t{ extern float g_drawStep; addModOrClamp(this->animation, &this->frame, 0.5f * g_drawStep, FALSE); }'),
    ],
    'JSRF/Effect/CPlacedEffect.cpp': [
        ('\tcase 0xD:\n\t\taddModOrClamp(this->animation, &this->frame, 0.5f, FALSE);',
         '\tcase 0xD:\n\t\t{ extern float g_drawStep; addModOrClamp(this->animation, &this->frame, 0.5f * g_drawStep, FALSE); }'),
    ],
    'JSRF/Stage/CPlacedModel.cpp': [
        ('\tthis->model->Draw(this->animation, this->frame);\n\taddModOrClamp(this->animation, &this->frame, 0.5f, FALSE);',
         '\tthis->model->Draw(this->animation, this->frame);\n\t{ extern float g_drawStep; addModOrClamp(this->animation, &this->frame, 0.5f * g_drawStep, FALSE); }'),
    ],
    'JSRF/Actor/CPathEnemy.cpp': [
        ('addModOrClamp(this->file->entries[15], &this->frame, 0.5f, FALSE);',
         '{ extern float g_drawStep; addModOrClamp(this->file->entries[15], &this->frame, 0.5f * g_drawStep, FALSE); }'),
    ],
    'JSRF/Actor/HoverMember_MAYBE.cpp': [
        ('addModOrClamp(this->file->entries[15], &this->frame, 0.5f, FALSE);',
         '{ extern float g_drawStep; addModOrClamp(this->file->entries[15], &this->frame, 0.5f * g_drawStep, FALSE); }'),
    ],
    'JSRF/Player/RailModel.cpp': [
        ('addModOrClamp(this->animation, &this->frame, 0.5f, FALSE);',
         '{ extern float g_drawStep; addModOrClamp(this->animation, &this->frame, 0.5f * g_drawStep, FALSE); }'),
    ],
    # The contact functions (src/JSRF/Player/PlayerLandState.cpp, PlayerDamage.cpp) take the hit's speed, a float, and
    # answer: their tables are called with one type, and x64 passes a float and an int in different registers.
    'JSRF/Player/CPlayer.hpp': [
        ('\tvoid DispatchDamage(int kind, float hitSpeed);',
         '\tint DispatchDamage(int kind, float hitSpeed);'),
        ('\tvoid DispatchContact(int kind, float hitSpeed);',
         '\tint DispatchContact(int kind, float hitSpeed);'),
        ('\tvoid GrindTimedContact_MAYBE(int animation, int hitSpeed);',
         '\tint GrindTimedContact_MAYBE(int animation, float hitSpeed);'),
        ('\tvoid GunContact(int animation, int hitSpeed);',
         '\tint GunContact(int animation, float hitSpeed);'),
        ('\tvoid AirGunContact(int animation, int hitSpeed);',
         '\tint AirGunContact(int animation, float hitSpeed);'),
        ('\tvoid GroundTimedContact_MAYBE(int animation, int hitSpeed);',
         '\tint GroundTimedContact_MAYBE(int animation, float hitSpeed);'),
        ('\tvoid AirTimedContact_MAYBE(int animation, int hitSpeed);',
         '\tint AirTimedContact_MAYBE(int animation, float hitSpeed);'),
        ('\tvoid MiscContact(int kind, int unused);',
         '\tint MiscContact(int kind, float unused);'),
        ('\tvoid damageMisc1(int kind, int unused);',
         '\tint damageMisc1(int kind, float unused);'),
        ('\tvoid ExplosionContact(int kind, int unused);',
         '\tint ExplosionContact(int kind, float unused);'),
        ('\tvoid damageExplosion(int kind, int unused);',
         '\tint damageExplosion(int kind, float unused);'),
        ('\tvoid FenceContact(int kind, int unused);',
         '\tint FenceContact(int kind, float unused);'),
        ('\tvoid damageMisc2(int kind, int unused);',
         '\tint damageMisc2(int kind, float unused);'),
        ('\tint ResetBoost(int animation, int hitSpeed);',
         '\tint ResetBoost(int animation, float hitSpeed);'),
        ('\tint ResetBoostToFlatSkate(int animation, int hitSpeed);',
         '\tint ResetBoostToFlatSkate(int animation, float hitSpeed);'),
        ('\tint damageFire(int kind, int unused);',
         '\tint damageFire(int kind, float unused);'),
    ],
    'JSRF/Player/PlayerLandState.hpp': [
        ('(CPlayer::*PlayerContactMethod)(int animation, int hitSpeed);',
         '(CPlayer::*PlayerContactMethod)(int animation, float hitSpeed);'),
    ],
    'JSRF/Player/PlayerAirState.hpp': [
        ('(CPlayer::*PlayerContactMethod)(int first, int second);',
         '(CPlayer::*PlayerContactMethod)(int animation, float hitSpeed);'),
    ],
    'MUSASHI/AsyncFile.cpp': [
        ('DWORD count, DWORD * done) {\n\tHRESULT hr;\n\tmemset(&this->overlapped',
         'DWORD count, DWORD * done) {\n\tHRESULT hr = S_OK;   // at the end of the file: the Xbox answers its own pointer, no failure\n\tmemset(&this->overlapped'),
    ],
    # The music's server (the vsync thread) reads the streams under ADXCRS's lock and the game's thread opened, stopped and
    # closed them without it. The Xbox's one core let the server finish first; on several, a close cleared the file's
    # handle under the server's read of it, a crash now and then as a stage's music changed.
    'CRI/adx_stmc.c': [
        ('\tADX_STM *stm = 0;\n\tSint32 i;\n\tfor (i = 0; i < adxstmf_rtim_num; i++) {',
         '\tADX_STM *stm = 0;\n\tSint32 i;\n\tADXCRS_Lock();\n\tfor (i = 0; i < adxstmf_rtim_num; i++) {'),
        ('\tif (i == adxstmf_rtim_num)\n\t\treturn 0;\n',
         '\tif (i == adxstmf_rtim_num) {\n\t\tADXCRS_Unlock();\n\t\treturn 0;\n\t}\n'),
        ('\tstm->used = 1;\n\treturn stm;',
         '\tstm->used = 1;\n\tADXCRS_Unlock();\n\treturn stm;'),
        ('\tcvFsSeek(stm->fh, stm->base + off, 0);\n\treturn cvFsTell(stm->fh) - stm->base;',
         '\tSint32 pos;\n\tADXCRS_Lock();\n\tcvFsSeek(stm->fh, stm->base + off, 0);\n\tpos = cvFsTell(stm->fh) - stm->base;\n\tADXCRS_Unlock();\n\treturn pos;'),
        ('\tif (stm->size == 0) {\n\t\tstm->readBytes = 0;\n\t\tstm->startPos = 0;\n\t\tstm->stat = 3;\n\t\treturn 1;',
         '\tADXCRS_Lock();\n\tif (stm->size == 0) {\n\t\tstm->readBytes = 0;\n\t\tstm->startPos = 0;\n\t\tstm->stat = 3;\n\t\tADXCRS_Unlock();\n\t\treturn 1;'),
        ('\tstm->startPos = ADXSTM_Tell(stm);\n\tstm->rtryCnt = 0;\n',
         '\tstm->startPos = ADXSTM_Tell(stm);\n\tstm->rtryCnt = 0;\n\tADXCRS_Unlock();\n'),
        ('void ADXSTM_Stop(ADX_STM *stm)\n{\n\tstm->stat = 1;\n\tif (stm->busy == 1 && stm->fh != 0) {\n\t\tcvFsStopTr(stm->fh);\n\t\tstm->busy = 0;\n\t}\n',
         'void ADXSTM_Stop(ADX_STM *stm)\n{\n\tADXCRS_Lock();\n\tstm->stat = 1;\n\tif (stm->busy == 1 && stm->fh != 0) {\n\t\tcvFsStopTr(stm->fh);\n\t\tstm->busy = 0;\n\t}\n\tADXCRS_Unlock();\n'),
        ('\tif (stm == 0)\n\t\treturn;\n\tstm->stat = 1;',
         '\tif (stm == 0)\n\t\treturn;\n\tADXCRS_Lock();\n\tstm->stat = 1;'),
        ('\tmemset(stm, 0, sizeof(ADX_STM));\n',
         '\tmemset(stm, 0, sizeof(ADX_STM));\n\tADXCRS_Unlock();\n'),
    ],
    'CRI/adx_tlk.c': [
        ('void ADXT_Stop(ADXT adxt)\n{\n',
         'void ADXT_Stop(ADXT adxt)\n{\n\tADXCRS_Lock();\n'),
        ('\tADXT_StopWithoutLsc(adxt);\n}\n\n// Address: 0x0013A720',
         '\tADXT_StopWithoutLsc(adxt);\n\tADXCRS_Unlock();\n}\n\n// Address: 0x0013A720'),
        ('\t\tadxt_detach_func_MAYBE(adxt);\n\tif (adxt->used == 1)',
         '\t\tadxt_detach_func_MAYBE(adxt);\n\tADXCRS_Lock();\n\tif (adxt->used == 1)'),
        ('\t\tLSC_Destroy(adxt->lsc);\n\tADXCRS_Lock();\n',
         '\t\tLSC_Destroy(adxt->lsc);\n'),
    ],
    # The forwards have the arguments and the answers they forward: without, they passed them only as long as the compiler
    # left the registers alone.
    'CRI/adx_rnas.c': [
        ('extern void mwRnaInit();',
         'extern void mwRnaInit(void);'),
        ('extern void mwRnaFinish();',
         'extern void mwRnaFinish(void);'),
        ('extern void mwRnaCreate();',
         'extern ADXRNA mwRnaCreate(SJ *sjo, Sint32 maxnch);'),
        ('void ADXRNA_Create()\n{\n\tmwRnaCreate();',
         'ADXRNA ADXRNA_Create(SJ *sjo, Sint32 maxnch)\n{\n\treturn mwRnaCreate(sjo, maxnch);'),
        ('extern void mwRnaStop();',
         'extern void mwRnaStop(ADXRNA rna);'),
        ('void ADXRNA_Stop()\n{\n\tmwRnaStop();',
         'void ADXRNA_Stop(ADXRNA rna)\n{\n\tmwRnaStop(rna);'),
        ('extern void mwRnaSetTransSw();',
         'extern void mwRnaSetTransSw(ADXRNA rna, Sint32 v);'),
        ('void ADXRNA_SetTransSw()\n{\n\tmwRnaSetTransSw();',
         'void ADXRNA_SetTransSw(ADXRNA rna, Sint32 v)\n{\n\tmwRnaSetTransSw(rna, v);'),
        ('extern void mwRnaSetPlaySw();',
         'extern void mwRnaSetPlaySw(ADXRNA rna, Sint32 v);'),
        ('void ADXRNA_SetPlaySw()\n{\n\tmwRnaSetPlaySw();',
         'void ADXRNA_SetPlaySw(ADXRNA rna, Sint32 v)\n{\n\tmwRnaSetPlaySw(rna, v);'),
        ('extern void mwRnaSetNumChan();',
         'extern void mwRnaSetNumChan(ADXRNA rna, Sint32 v);'),
        ('void ADXRNA_SetNumChan()\n{\n\tmwRnaSetNumChan();',
         'void ADXRNA_SetNumChan(ADXRNA rna, Sint32 v)\n{\n\tmwRnaSetNumChan(rna, v);'),
        ('extern void mwRnaSetSfreq();',
         'extern void mwRnaSetSfreq(ADXRNA rna, Sint32 v);'),
        ('void ADXRNA_SetSfreq()\n{\n\tmwRnaSetSfreq();',
         'void ADXRNA_SetSfreq(ADXRNA rna, Sint32 v)\n{\n\tmwRnaSetSfreq(rna, v);'),
        ('extern void mwRnaSetOutVol();',
         'extern void mwRnaSetOutVol(ADXRNA rna, Sint32 v);'),
        ('void ADXRNA_SetOutVol()\n{\n\tmwRnaSetOutVol();',
         'void ADXRNA_SetOutVol(ADXRNA rna, Sint32 v)\n{\n\tmwRnaSetOutVol(rna, v);'),
        ('extern void mwRnaSetBitPerSmpl();',
         'extern void mwRnaSetBitPerSmpl(ADXRNA rna, Sint32 v);'),
        ('void ADXRNA_SetBitPerSmpl()\n{\n\tmwRnaSetBitPerSmpl();',
         'void ADXRNA_SetBitPerSmpl(ADXRNA rna, Sint32 v)\n{\n\tmwRnaSetBitPerSmpl(rna, v);'),
        ('extern void mwRnaGetTime();',
         'extern void mwRnaGetTime(ADXRNA rna, Sint32 *ncount, Sint32 *tscale);'),
        ('void ADXRNA_GetTime()\n{\n\tmwRnaGetTime();',
         'void ADXRNA_GetTime(ADXRNA rna, Sint32 *ncount, Sint32 *tscale)\n{\n\tmwRnaGetTime(rna, ncount, tscale);'),
        ('extern void mwRnaGetNumData();',
         'extern Sint32 mwRnaGetNumData(ADXRNA rna);'),
        ('void ADXRNA_GetNumData()\n{\n\tmwRnaGetNumData();',
         'Sint32 ADXRNA_GetNumData(ADXRNA rna)\n{\n\treturn mwRnaGetNumData(rna);'),
        ('extern void mwRnaExecServer();',
         'extern void mwRnaExecServer(void);'),
        ('void ADXRNA_ExecServer()\n{\n\tmwRnaExecServer();',
         'void ADXRNA_ExecServer(void)\n{\n\tmwRnaExecServer();'),
        ('extern void mwRnaSetOutPan();',
         'extern void mwRnaSetOutPan(ADXRNA rna, Sint32 ch, Sint32 pan);'),
        ('void ADXRNA_SetOutPan()\n{\n\tmwRnaSetOutPan();',
         'void ADXRNA_SetOutPan(ADXRNA rna, Sint32 ch, Sint32 pan)\n{\n\tmwRnaSetOutPan(rna, ch, pan);'),
    ],
}

# The port's own hooks in Jet2's sources: what a test needs, and the fixes
# a PC needs (a thing the Xbox, with one core and its own addresses, never ran into).
HOOKS = {
    # The port's test hook, host/start.cpp: with JSRF_AUTO=1 the event scenes end at once and the text boxes that a
    # press moves on are moved on, as if A were pressed each tick. The scenes also end when start is held
    # (HostSkipEvent: hold to skip).
    'JSRF/Input/PadHost.hpp': [('extern int g_controllerReconnected_MAYBE;',
                                'extern int g_controllerReconnected_MAYBE;\nextern "C" int HostAutoSkip(void);\nextern "C" int HostSkipEvent(int startHeld);\n'
                                'extern "C" void HostScreen(const char * format, ...);')],
    # The game takes a read that is not done after 15 seconds for a damaged disc, says so and stops for good. The seconds
    # pass in a frame that stands still too (the Vita compiled an area's shaders for 20, with a read asked for before it),
    # and the read's next step is only taken in the frame after: so the reader must have been asked 150 times as well.
    'JSRF/Files/FileTypeReaders.cpp': [
        ('void freeCurrentFile();\n', 'void freeCurrentFile();\nstatic UINT s_readAsked;   // port: how often the reader was asked for the read in hand\n'
                                     'extern void HostLog(const char * format, ...);\n'),
        ('			if (perfCount.u.HighPart <= 0 && perfCount.u.LowPart < 15000000) {\n				return;\n			}\n			ShowProblemWithDisc();',
         '			s_readAsked++;\n			if (perfCount.u.HighPart <= 0 && perfCount.u.LowPart < 15000000 || s_readAsked < 150) {\n				return;\n			}\n'
         '			HostLog("a read of file %u of type %u is not done after 15 seconds: the disc error is shown", (UINT)this->currentFileId, (UINT)this->currentFileType);\n'
         '			ShowProblemWithDisc();'),
        ('				QueryPerformanceCounter(&this->perfCount2);\n', '				QueryPerformanceCounter(&this->perfCount2);\n				s_readAsked = 0;\n'),
        ('(perfCount.u.HighPart > 0 || perfCount.u.LowPart >= 15000000)) {\n				ShowProblemWithDisc();',
         '(perfCount.u.HighPart > 0 || perfCount.u.LowPart >= 15000000) && s_readAsked >= 150) {\n'
         '				HostLog("%s is not read after 15 seconds: the disc error is shown", this->pathFileName);\n				ShowProblemWithDisc();'),
    ],
    # A test that runs faster than the sound plays (JSRF_FAST) sees an ADX stream wait five seconds of its ticks for
    # room (error -2): the disc error is not shown for it (the x64 build has this in its own CTrtADXStreamManagerXbox)
    'JSRF/Sound/CTrtADXStreamManagerXbox.cpp': [
        ('#include <string.h>\n', '#include <string.h>\nextern "C" int HostFast(void);   // host/device.cpp\n'),
        ('			this->errorCode = err;\n			ShowProblemWithDisc();', '			this->errorCode = err;\n			if (!HostFast()) ShowProblemWithDisc();'),
    ],
    # (the build has this one in its own src/JSRF/Mission/CMission.cpp; tools/tickcopy.py reads it)
    'JSRF/Mission/CMission.cpp': [
        ('				if (g_SaveData.GetEventSeen(calls[i].args[0].i) && (g_activeControllerInput_MAYBE.pressedButtonMask & 5)) {',
         '				if (HostSkipEvent(g_activeControllerInput_MAYBE.heldButtonMask & 1) || g_SaveData.GetEventSeen(calls[i].args[0].i) && (g_activeControllerInput_MAYBE.pressedButtonMask & 5)) {'),
    ],
    'JSRF/Event/CEventPlayer.cpp': [
        ('		if (g_SaveData.GetEventSeen(this->eventId) && (g_activeControllerInput_MAYBE.pressedButtonMask & 5)) {',
         '		if (HostSkipEvent(g_activeControllerInput_MAYBE.heldButtonMask & 1) || g_SaveData.GetEventSeen(this->eventId) && (g_activeControllerInput_MAYBE.pressedButtonMask & 5)) {'),
    ],
    # A line that names a pad's button names the key instead for a player on the keyboard (MenuKeyText,
    # src/JSRF/Menu/MenuKeys.cpp): "Press the B Button to go back." Where the game draws a line and where it measures one.
    'JSRF/Hud/TextGlyphs.cpp': [
        # (and a character the font has no glyph of is a blank: src/JSRF/Hud/CTextRenderer.cpp has the same)
        ('''		if (page >= g_fontSheets[1].pages) {
			cell = -1;
			page = 0;
		}
		out->page = page;
		out->sheet = 1;''', '''		if (page >= g_fontSheets[1].pages || entry == -1) {
			cell = -1;
			page = 0;
		}
		out->page = page;
		out->sheet = 1;'''),
        ('void drawText(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str) {\n',
         'char * MenuKeyText(char * text);\n'
         'void drawText(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str) {\n'
         '	str = MenuKeyText(str);\n'),
        ('void drawTextEx(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str) {\n',
         'void drawTextEx(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str) {\n'
         '	str = MenuKeyText(str);\n'),
        ('float TextStringWidth(float scaleFactor, char * text) {\n',
         'float TextStringWidth(float scaleFactor, char * text) {\n'
         '	text = MenuKeyText(text);\n'),
    ],
    # A glyph's rows of the font page half a texel inside its cell (src/JSRF/Hud/CTextRenderer.cpp has the same): the
    # cells touch and text is filtered, so the top row of pixels read half of the last row of the cell above, a line
    # over the s of "Immortals" (the bottom of the g above it on the page).
    'JSRF/Hud/CTextRenderer.cpp': [
        ('''			glyph->v0 = row * g_fontSheets[1].dv;
			glyph->v1 = glyph->v0 + g_fontSheets[1].dv;''',
         '''			glyph->v0 = row * g_fontSheets[1].dv + 0.5f / g_fontSheets[1].textureWidth;
			glyph->v1 = row * g_fontSheets[1].dv + g_fontSheets[1].dv - 0.5f / g_fontSheets[1].textureWidth;'''),
    ],
    'JSRF/Hud/CTextBox.cpp': [
        # the buttons a dialogue names, as the pad has them: in the lines laid out, as the letters come one by one
        ('void CTextBox::LayOutLines() {\n', 'void MenuKeySymbols(char * text);   // Menu/MenuKeys.cpp\nvoid CTextBox::LayOutLines() {\n'),
        ('''		if (this->layoutLine >= this->lineCount) {
			break;
		}
	}
''', '''		if (this->layoutLine >= this->lineCount) {
			break;
		}
	}
	for (UINT i = 0; i < (UINT)this->lineCount; i++) MenuKeySymbols(this->lines[i].text);
'''),
        ('''		if (this->canSkip != 0
			&& ((g_inputs[0].pressedButtonMask & 4)''', '''		if (this->canSkip != 0
			&& ((HostScreen("text:writing"), HostAutoSkip()) || (g_inputs[0].pressedButtonMask & 4)'''),
        ('''			if (g_inputs[0].pressedButtonMask & 4) {
				this->AdvanceLine();''', '''			HostScreen("text:written line=%d of=%d %.200s", this->line, this->lineCount, this->buffer);
			if (HostAutoSkip() || (g_inputs[0].pressedButtonMask & 4)) {
				this->AdvanceLine();'''),
    ],
    # What a test's script steps on (host/script.cpp, JSRF_SCRIPT): each of these screens says, every tick it reads the
    # pad, that it does and what is under its cursor. The save menu: its list of devices, of the three saves or the
    # Yes and No (cursor 0 is Yes), whether it saves or loads, and which of the three saves are used.
    # The black bars of the event scenes and the talks are not drawn when the player has them off (jsrf.ini's bars=0,
    # host/window.cpp): the scene is the whole picture, its subtitles over it.
    'JSRF/Menu/ScreenBars.cpp': [
        ('\t\tthis->child->SetScale(this->scale, 0);\n\t\tif (this->child->BeginBatch() >= 0) {',
         '\t\tthis->child->SetScale(this->scale, 0);\n\t\tif (HostCutsceneBars() && this->child->BeginBatch() >= 0) {'),
        ('void CScreenBars::DrawListDefault(unsigned phase) {',
         'extern "C" int HostCutsceneBars(void);   // host/window.cpp\nvoid CScreenBars::DrawListDefault(unsigned phase) {'),
    ],
    'JSRF/Menu/CSaveMenu.cpp': [
        ('''		if (this->inputEnabled_MAYBE) {
			InputMenu();''', '''		if (this->inputEnabled_MAYBE) {
			HostScreen("save:%s mode=%s cursor=%d used=%d%d%d", this->current == 0 ? "devices" : this->current == 1 ? "slots" : "confirm",
			           this->mode == 0 ? "save" : "load", this->menus[this->current].cursor, this->slots[0].used == TRUE, this->slots[1].used == TRUE, this->slots[2].used == TRUE);
			InputMenu();'''),
    ],
    # the logos: which of the four, coming in, shown (a press ends it) or going out, then the legal screen, which no
    # press ends before seven seconds
    'JSRF/Menu/Opening.cpp': [
        ('''void Opening::Exec0Default() {
	g_lpActMan->DrawChildren();''', '''void Opening::Exec0Default() {
	if (this->logoDisplayState < 12) HostScreen("logos logo=%d %s", (int)this->logoDisplayState / 3, this->logoDisplayState % 3 == 0 ? "in" : this->logoDisplayState % 3 == 1 ? "shown" : "out");
	else HostScreen("logos legal");
	g_lpActMan->DrawChildren();'''),
    ],
    # a message box, with its words
    'JSRF/Actor/CSysPortalManager.cpp': [
        ('#include "../Hud/Timer.hpp"\n', '#include "../Hud/Timer.hpp"\nextern "C" void HostScreen(const char * format, ...);   // host/script.cpp\n'),
        ('''	case 1:
		if (this->controller >= 0) {
			this->CheckOwnerPadInput();''', '''	case 1:
		HostScreen("message %s", this->message ? this->message : "");
		if (this->controller >= 0) {
			this->CheckOwnerPadInput();'''),
    ],
    # a box of two choices (cursor 0 is the first, Yes)
    'JSRF/Menu/CChoiceBox.cpp': [
        ('void CChoiceBox::ReadChoiceAnyPad() {\n', 'void CChoiceBox::ReadChoiceAnyPad() {\n	HostScreen("choice cursor=%d", *this->choice);\n'),
        ('void CChoiceBox::ReadChoiceInput() {\n', 'void CChoiceBox::ReadChoiceInput() {\n	HostScreen("choice cursor=%d", *this->choice);\n'),
    ],
    # The fixes a PC needs: on the Xbox they could not happen, or did nothing.
    # A cubic curve's point at 0 is a copy of 16 bytes at its key descriptor (the descriptor's addresses, read as
    # floats): on the Xbox, whose addresses are below 64 MB, that is 0 to within 1e-36; on a PC an address can be any
    # float, and the first frame of a jump (AirborneState) or a blend took it as a point. The origin, as the Xbox's.
    'MUSASHI/LinearCurve.cpp': [
        ('\t\tCopyVector16((float *)out, (const float *)this->keys);',
         '\t\tstatic const __declspec(align(16)) float origin[4] = { 0 };\n\t\tCopyVector16((float *)out, origin);'),
    ],
    # The European discs (and the Sega GT 2002 double pack's) have a sixth language in an event's dialogue, Italian:
    # read as Jet2's five, the subtitles of the first event with words crashed the game. Such a section is made the
    # five's first, where it is (host/files.cpp HostEventDialogue); the USA's and Japan's are left as they are.
    'JSRF/Files/EventFiles.cpp': [
        ('#include "../Core/CTextureSlots.hpp"\n',
         '#include "../Core/CTextureSlots.hpp"\nextern "C" void __cdecl HostEventDialogue(void * section, unsigned size);   // host/files.cpp\n'),
        ('				if (entry->size != 0) parseEventDatDialogue_LTCG(info, (UINT *)(entry + 1), this->eventState.language);',
         '				if (entry->size != 0) HostEventDialogue(entry + 1, entry->size);\n'
         '				if (entry->size != 0) parseEventDatDialogue_LTCG(info, (UINT *)(entry + 1), this->eventState.language);'),
    ],
    # The menus' texts of the language chosen, from a European disc's executable (src/JSRF/Files/Europe.cpp): the
    # tables that are globals are given theirs before the game starts, and a function's statics where it uses them.
    'JSRF/Jet2.cpp': [
        ('#include "Event/Action.hpp"\n', '#include "Event/Action.hpp"\n#include "Files/Europe.hpp"\n'),
        ('\tg_lpActMan = new CActMan(NULL, 0);', '\tEuropeTexts();\n\tg_lpActMan = new CActMan(NULL, 0);'),
    ],
    'JSRF/Menu/CharacterGridMenu.cpp': [
        ('g_choiceMenuTexts[g_Language.Get() * 3 + this->choice]',
         'EuropeFlat(EUROPE_g_choiceMenuTexts, g_choiceMenuTexts)[g_Language.Get() * 3 + this->choice]'),
        ('\tstatic MenuLabel g_padPromptLabels[23] = {', '\tstatic MenuLabel g_padPromptLabelsUsa[23] = {'),
        ('\tfor (int i = 0; g_padPromptLabels[i].language != -1; i++) {',
         '\tMenuLabel * g_padPromptLabels = (MenuLabel *)EuropeLabels(EUROPE_g_padPromptLabels, g_padPromptLabelsUsa);\n'
         '\tfor (int i = 0; g_padPromptLabels[i].language != -1; i++) {'),
    ],
    # A talk's file has Japanese and English alone, and a talk in French, German or Spanish read tables that are not
    # there (the first talk of a new game crashed). The European discs' PTE files have every language, six as their
    # events' dialogue: those are read where the disc has them, as five, and a file without the language chosen is
    # read in English (host/files.cpp HostTalkEventFile, HostTalkEventLanguage).
    'JSRF/Files/TalkEventFiles.cpp': [
        ('#include "Language.hpp"\n',
         '#include "Language.hpp"\nextern "C" const char * HostTalkEventFile(const char * name);   // host/files.cpp\n'
         'extern "C" int HostTalkEventLanguage(void * file, unsigned size, int language);\n'),
        ('		strcat(path, filename);\n		if (this->BeginReadFromPath(path, &this->eventBin)) {',
         '		strcat(path, HostTalkEventFile(filename));\n		if (this->BeginReadFromPath(path, &this->eventBin)) {'),
        ('			parseTalkEvent_LTCG((UINT *)this->eventBin, *link, (eLANGUAGE)this->eventState.language);',
         '			parseTalkEvent_LTCG((UINT *)this->eventBin, *link, (eLANGUAGE)HostTalkEventLanguage(this->eventBin, this->fileSize, this->eventState.language));'),
    ],
    # Suspend stops the thread where it is, which can be inside the heap (host/threads.cpp HostSuspendThread)
    'MUSASHI/CAlertableThread.hpp': [
        ('#include "CEventGroup.hpp"\n', '#include "CEventGroup.hpp"\nextern "C" void __stdcall HostSuspendThread(HANDLE thread);   // host/threads.cpp\n'),
        ('\t\t\tSuspendThread(this->thread);\n\t\t\treturn S_OK;',
         '\t\t\tHostSuspendThread(this->thread);\n\t\t\treturn S_OK;'),
    ],
    # The error of a stream that recovers by itself is set and cleared again in the same check, which on one core
    # nothing saw between; on several the game's thread reads it there (CTrtADXStreamManagerXbox::Exec0Default) and
    # shows the damaged disc screen. The check works on a copy and stores what it ends with.
    'CRI/adx_tsvr.c': [
        ('''void ADXT_ExecErrChk(ADXT adxt)
{
	Sint32 stat = adxt->stat;
	if (stat == 3 && adxt->pause_flag == 0 && ADXT_GetStat(adxt->sjd) != stat) {
		Sint32 pos = ADXB_GetLpStartOfst(adxt->sjd);
		if (adxt->edecpos == pos) {
			adxt->edeccnt++;
			if (adxt->edeccnt > adxt->svrfreq * 5)
				adxt->ercode = -2;
		} else {
			adxt->edeccnt = 0;
		}
		adxt->edecpos = pos;
		if (adxt->ercode != 0) {
			if (adxt->autorcvr == 1 || adxt->autorcvr == 2)
				ADXT_Stop(adxt);
			if (adxt->autorcvr != 0) {
				adxt->ercode = 0;
				adxt->edeccnt = 0;
			}
		}
	} else {
		adxt->edeccnt = 0;
	}
	if (stat >= 1 && stat <= 3 && adxt->pause_flag == 0 && ADXT_GetStat(adxt->sjd) != 3
	    && (adxt->sji == 0 || adxt->sji->vtbl->GetNumData(adxt->sji, 1) < 0x40)) {
		adxt->eshrtcnt++;
		if (stat == 3) {
			if (adxt->eshrtcnt > adxt->svrfreq * 5)
				adxt->ercode = -1;
		} else {
			if (adxt->eshrtcnt > adxt->svrfreq * 20)
				adxt->ercode = -1;
		}
		if (adxt->ercode != 0) {
			if (adxt->autorcvr == 1)
				ADXT_Stop(adxt);
			else if (adxt->autorcvr == 2)
				adxt_RcvrReplay(adxt);
			if (adxt->autorcvr != 0) {
				adxt->ercode = 0;
				adxt->eshrtcnt = 0;
			}
		}
	} else {
		adxt->eshrtcnt = 0;
	}
	if (adxt->stm != 0 && ADXT_GetStat(adxt->stm) == 4) {
		if (adxt->autorcvr == 1)
			ADXT_Stop(adxt);
		else if (adxt->autorcvr == 2)
			adxt_RcvrReplay(adxt);
		if (adxt->autorcvr != 0) {
			adxt->ercode = 0;
			adxt->eshrtcnt = 0;
		}
	}
}
''',
         '''void ADXT_ExecErrChk(ADXT adxt)
{
	Sint32 stat = adxt->stat;
	Sint32 ercode0 = adxt->ercode, ercode = ercode0;
	if (stat == 3 && adxt->pause_flag == 0 && ADXT_GetStat(adxt->sjd) != stat) {
		Sint32 pos = ADXB_GetLpStartOfst(adxt->sjd);
		if (adxt->edecpos == pos) {
			adxt->edeccnt++;
			if (adxt->edeccnt > adxt->svrfreq * 5)
				ercode = -2;
		} else {
			adxt->edeccnt = 0;
		}
		adxt->edecpos = pos;
		if (ercode != 0) {
			if (adxt->autorcvr == 1 || adxt->autorcvr == 2)
				ADXT_Stop(adxt);
			if (adxt->autorcvr != 0) {
				ercode = 0;
				adxt->edeccnt = 0;
			}
		}
	} else {
		adxt->edeccnt = 0;
	}
	if (stat >= 1 && stat <= 3 && adxt->pause_flag == 0 && ADXT_GetStat(adxt->sjd) != 3
	    && (adxt->sji == 0 || adxt->sji->vtbl->GetNumData(adxt->sji, 1) < 0x40)) {
		adxt->eshrtcnt++;
		if (stat == 3) {
			if (adxt->eshrtcnt > adxt->svrfreq * 5)
				ercode = -1;
		} else {
			if (adxt->eshrtcnt > adxt->svrfreq * 20)
				ercode = -1;
		}
		if (ercode != 0) {
			if (adxt->autorcvr == 1)
				ADXT_Stop(adxt);
			else if (adxt->autorcvr == 2)
				adxt_RcvrReplay(adxt);
			if (adxt->autorcvr != 0) {
				ercode = 0;
				adxt->eshrtcnt = 0;
			}
		}
	} else {
		adxt->eshrtcnt = 0;
	}
	if (adxt->stm != 0 && ADXT_GetStat(adxt->stm) == 4) {
		if (adxt->autorcvr == 1)
			ADXT_Stop(adxt);
		else if (adxt->autorcvr == 2)
			adxt_RcvrReplay(adxt);
		if (adxt->autorcvr != 0) {
			ercode = 0;
			adxt->eshrtcnt = 0;
		}
	}
	if (ercode != ercode0)
		adxt->ercode = ercode;
}
'''),
    ],
    # A player of controller 4 (someControllerMapping) reads g_inputs[4], which in the Xbox's image is
    # g_activeControllerInput_MAYBE, right after the array. The two are host/globals.asm's,
    # one after the other, rather than wherever the compiler puts them.
    'JSRF/Input/PadHost.cpp': [
        ('Inputs g_inputs[4] = { 0 };\n',
         '// g_inputs[4]: host/globals.asm\ntypedef char InputsSize[sizeof(Inputs) == 0x40];   // as the assembly has it\n'),
        ('Inputs g_activeControllerInput_MAYBE = { 0 };\n',
         '// g_activeControllerInput_MAYBE: host/globals.asm, right after g_inputs\n'),
    ],
    # A save signed by an Xbox or xemu is not refused for its signature (host/files.cpp HostSignatureCompare): every
    # memcmp of these is of a stored signature and a computed one.
    'JSRF/Mission/Progress.cpp': [('#include "../../MUSASHI/CMGameGL.hpp"\n', '#include "../../MUSASHI/CMGameGL.hpp"\n#define memcmp(a, b, n) HostSignatureCompare(a, b, n)   // host/files.cpp\nextern "C" int __cdecl HostSignatureCompare(const void * a, const void * b, size_t bytes);\n')],
    'JSRF/Menu/VersusTagSaves.cpp': [('#include "../Input/PadHost.hpp"\n', '#include "../Input/PadHost.hpp"\n#define memcmp(a, b, n) HostSignatureCompare(a, b, n)   // host/files.cpp\nextern "C" int __cdecl HostSignatureCompare(const void * a, const void * b, size_t bytes);\n')],
    'JSRF/Files/FileManager.cpp': [
        # the online world's arenas are versus missions' files (src/JSRF/Mission/NetDoors.cpp)
        ('\t\treadOk = this->BeginReadFromPath(missionBinPath, ', '\t\tNetDoorsPath(missionBinPath, this->missionId);\n\t\treadOk = this->BeginReadFromPath(missionBinPath, '),
        ('\t\treadOk = this->BeginReadFromPath(path, &this->missionDatFile);', '\t\tNetDoorsPath(path, this->missionDatId);\n\t\treadOk = this->BeginReadFromPath(path, &this->missionDatFile);'),
        # a picture of the player's own in mods/graffiti is their graffiti of the size (host/textures.cpp HostModGraffiti),
        # whatever is chosen in the game: not in a versus game, whose four are its four players'
        ('\tUINT n = 0;\n\tif (!g_SaveData.GetCustomTagSelected(this->tagGangOrPlayer, (eTAGTYPE)this->tagSize, this->multiplayer)) {\n\t\tfor (UINT row = y * 32;',
         '\tUINT n = 0;\n\tstatic DWORD s_modTag[0x10000];\n\tif (gang == 0 && !this->multiplayer && HostModGraffiti(size, s_modTag)) {\n'
         '\t\tfor (UINT row = y * 32; row < (y + h) * 32; row++)\n\t\t\tfor (UINT col = x * 128; col < (x + w) * 128; col++) g_combinedImage[row * 1024 + col] = s_modTag[n++];\n'
         '\t\tif (!g_SaveData.GetCustomTagSelected(this->tagGangOrPlayer, (eTAGTYPE)this->tagSize, this->multiplayer)) VirtualFree(this->tagFile, 0, MEM_RELEASE), this->tagFile = NULL;\n'
         '\t\treturn;\n\t}\n'
         '\tif (!g_SaveData.GetCustomTagSelected(this->tagGangOrPlayer, (eTAGTYPE)this->tagSize, this->multiplayer)) {\n\t\tfor (UINT row = y * 32;'),
        # the graffiti file is freed after each picture is copied, then again after the image is written: a second
        # release could hit whatever had the address since
        ('\tCloseHandle(hFile);\n\tVirtualFree(this->tagFile, 0, MEM_RELEASE);\n\treturn TRUE;\n}\n\n// Address: 0x0002D950',
         '\tCloseHandle(hFile);\n\tVirtualFree(this->tagFile, 0, MEM_RELEASE);\n\tthis->tagFile = NULL;\n\treturn TRUE;\n}\n\n// Address: 0x0002D950'),
        ('\tCloseHandle(hFile);\n\tVirtualFree(this->tagFile, 0, MEM_RELEASE);\n\treturn TRUE;\n}\n\n// Address: 0x0002D9D0',
         '\tCloseHandle(hFile);\n\tVirtualFree(this->tagFile, 0, MEM_RELEASE);\n\tthis->tagFile = NULL;\n\treturn TRUE;\n}\n\n// Address: 0x0002D9D0'),
        ('\tCloseHandle(hFile);\n\tVirtualFree(this->tagFile, 0, MEM_RELEASE);\n\treturn TRUE;\n}\n\n// Address: 0x0002DA70',
         '\tCloseHandle(hFile);\n\tVirtualFree(this->tagFile, 0, MEM_RELEASE);\n\tthis->tagFile = NULL;\n\treturn TRUE;\n}\n\n// Address: 0x0002DA70'),
        ('\t\tVirtualFree(this->tagFile, 0, MEM_RELEASE);\n\t\treturn;\n\t}\n', '\t\tVirtualFree(this->tagFile, 0, MEM_RELEASE);\n\t\tthis->tagFile = NULL;\n\t\treturn;\n\t}\n'),
        ('#include "Language.hpp"\n', '#include "Language.hpp"\nvoid NetDoorsPath(char * path, UINT missionId);\nextern "C" int HostModGraffiti(int size, void * out);\n#define memcmp(a, b, n) HostSignatureCompare(a, b, n)   // host/files.cpp\nextern "C" int __cdecl HostSignatureCompare(const void * a, const void * b, size_t bytes);\n')],
    # the bands with the names of the online world's own doors (src/JSRF/Mission/NetDoors.cpp)
    'JSRF/Mission/MissionWindowInterface.cpp': [('\t\t\tif (entry < 0x17) {', '\t\t\tif (entry < 0x17 || entry >= 0x100) {')],
    'JSRF/Graffiti/GraffitiTagSave.cpp': [('#include "../Input/PadHost.hpp"\n', '#include "../Input/PadHost.hpp"\n#define memcmp(a, b, n) HostSignatureCompare(a, b, n)   // host/files.cpp\nextern "C" int __cdecl HostSignatureCompare(const void * a, const void * b, size_t bytes);\n')],
    # Loading a save sets every player's character to -1 (CSaveMenu), and character select then indexes
    # someCharIdMapping with it. On the Xbox the 32-bit index wraps to the word before the array, charIdToIcon_MAYBE's
    # last (0x29), which no cell has, so the cursor starts on the first unlocked character; on x64 the DWORD index is
    # 4 GB past the array and the game crashed loading a save from the title. The same word here.
    'JSRF/Menu/CCharacterSelectOverlay.cpp': [
        # (what a test's script steps on, as the save menu above)
        ('''		} else {
			this->State3();''', '''		} else {
			extern BOOL NetCharacterMine(int character);
			HostScreen("character cursor=%d mine=%d", this->cursor, (int)NetCharacterMine(someCharIdArray[this->cells[this->cursor].id]));
			this->State3();'''),
        ('	this->character = someCharIdMapping[g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1)];',
         '	UINT charId = g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1);\n'
         '	extern BOOL NetCharacterMine(int character);\n'
         '	extern int NetCharacterStart(void);\n'
         '	if (charId < 24 && !NetCharacterMine((int)charId)) charId = (UINT)NetCharacterStart();   // (online: one they have, their gang\'s own)\n'
         '	this->character = charId < 24 ? someCharIdMapping[charId] : (ePLAYERCHARID)0x29;'),
        # the cash of the online world (Hud/GangWar.cpp): a character that is not the player's is bought, not taken,
        # and what the one in the middle costs is under its name
        ('void CCharacterSelectOverlay::ConfirmCharacter() {\n	if (g_lpActMan->GetGlobal((eGLOBAL)0x1AD) == 0) {\n',
         'BOOL NetCharacterTake(int character);\nvoid NetCharacterPrice(int character);\n'
         'void CCharacterSelectOverlay::ConfirmCharacter() {\n	if (!NetCharacterTake(someCharIdArray[this->cells[this->cursor].id])) return;\n'
         '	if (g_lpActMan->GetGlobal((eGLOBAL)0x1AD) == 0) {\n'),
        ('		drawText(320.0f - width, 416.0f, 1.1f, 0xFF000064, 0.8f, 0.8f, charNames[g_Language.Get()][someCharIdArray[this->cells[this->cursor].id]]);\n',
         '		drawText(320.0f - width, 416.0f, 1.1f, 0xFF000064, 0.8f, 0.8f, charNames[g_Language.Get()][someCharIdArray[this->cells[this->cursor].id]]);\n'
         '		extern void NetCharacterPrice(int character);\n'
         '		NetCharacterPrice(someCharIdArray[this->cells[this->cursor].id]);\n'),
    ],
    # the save points' character page online, as the garage's character select above: a character that is not the
    # player's is dark, and what the one under the cursor costs is at the bottom (the buying is CPauseScreen::SelectItem's,
    # src/JSRF/Input/PauseScreenInput.cpp)
    'JSRF/Menu/CharacterPortraits.cpp': [
        ('				if (menu->GetItemValue(1, i) == 0) {\n',
         '				extern BOOL NetCharacterMine(int character);\n'
         '				if (menu->GetItemValue(1, i) == 0 && NetCharacterMine(someCharIdArray[menu->GetItemId(1, i)])) {\n'),
        ('		drawText(576.0f - width, 410.0f, 1.1f, 0xFFFFFFFF, 0.7f, 0.7f, g_backLineTexts[g_Language.Get()]);\n',
         '		drawText(576.0f - width, 410.0f, 1.1f, 0xFFFFFFFF, 0.7f, 0.7f, g_backLineTexts[g_Language.Get()]);\n'
         '		extern void NetCharacterPrice(int character);\n'
         '		NetCharacterPrice(someCharIdArray[menu->GetItemId(1, menu->GetPageSelection(1))]);\n'),
    ],
    # The versus stages' effects (effect file 5) are read with the player effects of entry 25 of g_effectPaths, which has
    # 25: on the Xbox the word after the table, g_effectPathPtcl00_MAYBE's one path. Here the two are wherever the
    # linker puts them, and the versus mode crashed loading its first stage. The same path, by its name.
    # An enemy without effects (14, 20, 21 in g_enemyEffectFiles) releases file -1: on the Xbox the words before
    # g_effectFileStates are zero, so nothing is loaded; here they are another table's, the shared records' counts on
    # the Mac.
    'JSRF/Effect/EffectView.cpp': [
        ('	if (!g_effectFileStates[id].loaded) return;', '	if (id < 0 || !g_effectFileStates[id].loaded) return;'),
        ('	strcpy(g_effectPathBuffer, g_effectPaths[id]);',
         '	extern char * g_effectPathPtcl00_MAYBE[1];\n'
         '	strcpy(g_effectPathBuffer, id == 25 ? g_effectPathPtcl00_MAYBE[0] : g_effectPaths[id]);'),
    ],
    # The test trace (JSRF_TRACE, host/device.cpp): the first player's state once a 60 Hz frame, to compare the builds
    # and the update rates with each other: the position, the two speeds, the three angles, the movement state and the
    # game's random number. 0 while there is no player.
    'JSRF/Player/CPlayer.cpp': [('#include "../../MUSASHI/CMGameGL.hpp"\n', '''#include "../../MUSASHI/CMGameGL.hpp"
extern "C" int HostPlayerState(float * f, int * i) {
	if (!g_lpActMan) return 0;
	CPlayer * p = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
	if (!p) return 0;
	f[0] = p->position.x; f[1] = p->position.y; f[2] = p->position.z;
	f[3] = p->speedForwards; f[4] = p->someSpeed;
	i[0] = p->angleX; i[1] = (int)p->angleY; i[2] = p->angleZ; i[3] = (int)p->movementState; i[4] = (int)g_dwRandom;
	return 1;
}
// The game's state as a hash (host/device.cpp StateHash): what a network session compares between its machines, and
// its parts: the two random numbers, the globals, every player (position, speeds, angles, movement state, cans), the
// count of actions
#include "../Core/FRNG.hpp"
static unsigned HashWords(unsigned hash, const void * data, unsigned bytes) {
	const unsigned char * p = (const unsigned char *)data;
	for (unsigned i = 0; i < bytes; i++) hash = (hash ^ p[i]) * 16777619u;
	return hash;
}
extern "C" unsigned HostStateHash(unsigned * parts) {
	parts[0] = parts[1] = parts[2] = parts[3] = 0;
	if (!g_lpActMan) return 0;
	unsigned random[2] = { g_dwRandom, g_fRng.state };
	parts[0] = HashWords(2166136261u, random, sizeof random);
	parts[1] = 2166136261u;
	for (int g = 0; g < GLOBAL_CNT; g++) {
		if (g >= eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER && g < eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + 4) continue;   // addresses
		DWORD value = g_lpActMan->GetGlobal((eGLOBAL)g);
		parts[1] = HashWords(parts[1], &value, sizeof value);
	}
	parts[2] = 2166136261u;
	for (int id = eACTID_PLAYER_MIN; id <= eACTID_PLAYER_MAX; id++) {
		CPlayer * p = (CPlayer *)g_lpActMan->GetAction((eACTID)id);
		if (!p) continue;
		float f[5] = { p->position.x, p->position.y, p->position.z, p->speedForwards, p->someSpeed };
		int i[6] = { id, (int)p->angleX, (int)p->angleY, (int)p->angleZ, (int)p->movementState, (int)p->cans };
		parts[2] = HashWords(HashWords(parts[2], f, sizeof f), i, sizeof i);
	}
	parts[3] = g_lpActMan->m_dwActCount;
	return HashWords(2166136261u, parts, 4 * sizeof *parts);
}
// JSRF_CANS=n (host/device.cpp): the first player starts with n cans, so that a test can boost; 0 while there is no
// player yet
extern "C" int HostPlayerCans(int n) {
	CPlayer * p = g_lpActMan ? (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN) : NULL;
	if (!p) return 0;
	if (p->cans < n) p->cans = n;
	return 1;
}
// JSRF_AT=x,y,z,angle (host/device.cpp): the first player put there once play begins, facing that way (angleY, as a
// report's "player" line gives it), so that a test stands where a report was taken; 0 while there is no player yet
#include "../Event/PlayerCamera.hpp"
extern "C" int HostPlayerPlace(const float * at, int angleY) {
	CPlayer * p = g_lpActMan ? (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN) : NULL;
	if (!p) return 0;
	p->position.x = p->lastPosition.x = at[0];
	p->position.y = p->lastPosition.y = at[1];
	p->position.z = p->lastPosition.z = at[2];
	p->angleY = (UINT)angleY;
	p->speedForwards = 0.0f;
	// and its camera behind it, as after a respawn, where the mission's start had put it
	if (PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(p->cameraActID)) {
		camera->PlaceBehindPlayer(&camera->pos, &camera->target);
		camera->hasKeptYaw = 0;
	}
	return 1;
}
''')],
}

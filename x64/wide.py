"""The game's pointers kept in 32-bit integers, declared as the pointers they are, for the files that are Jet2's: each
(old, new) must occur exactly once in the file as build.py's other changes leave it (x64/edits.py,
x64/ptr32_fixes.py). A file of src/ is changed there. tools/widecheck.py counts what is left."""

WIDE = {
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
    ],
    # pointer-table sizes follow the element type
    "JSRF/Effect/EffectView.cpp": [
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
    ],
    "JSRF/Files/CacheCarEndingFiles.cpp": [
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
    ],
    "JSRF/Files/TitleFiles.cpp": [
        ('this->titleBinB = (void * __ptr32 *)operator new(this->titleBinBCount * 4);',
         'this->titleBinB = (void * __ptr32 *)operator new(this->titleBinBCount * sizeof(*this->titleBinB));'),
        ('this->titleBinA = (void * __ptr32 *)operator new(this->titleBinACount * 4);',
         'this->titleBinA = (void * __ptr32 *)operator new(this->titleBinACount * sizeof(*this->titleBinA));'),
        ('this->titleModels = (Progress * __ptr32 *)operator new(this->titleModelCount * 4);',
         'this->titleModels = (Progress * __ptr32 *)operator new(this->titleModelCount * sizeof(*this->titleModels));'),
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
    ],
    "JSRF/Files/EventFiles.cpp": [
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
        ('\tFileSectionEntry first; // 0x10\n'
         '};\n',
         '\tFileSectionEntry first; // 0x10\n'
          '};\n'
          "// An entry's data and the entry after it: the offsets are from the start of the section that holds the entry.\n"
          'inline void * SectionData(FileSection * section, FileSectionEntry * entry) { return (BYTE *)section + entry->offset; }\n'
          'inline FileSectionEntry * SectionNext(FileSection * section, FileSectionEntry * entry) { return (FileSectionEntry *)((BYTE *)section + entry->next); }\n'),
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
    # the state hash of a versus game takes of a global that holds a pointer only that it is set
    'JSRF/Player/CPlayer.cpp': [
        ('		DWORD value = g_lpActMan->GetGlobal((eGLOBAL)g);',
         '		DWORD value = g_lpActMan->GetGlobalPointer((eGLOBAL)g) ? 1 : g_lpActMan->GetGlobal((eGLOBAL)g);'),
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
}

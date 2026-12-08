/* JSRF: JSRF/Files/WideFiles.hpp
The bytes of data files as they are in the file, in members of fixed width, apart from the game's
in-memory structures (whose pointers are as wide as the build makes them). A file is read through
these; the game's structure is filled member by member.
*/
#ifndef WIDEFILES_HPP
#define WIDEFILES_HPP

#include <xtl.h>
#include <stddef.h>

// ---- BEGIN texture record (CTextureSlots.cpp) ----------------------------------------------
// The record of a texture in the texture and .dat files: the key, three reserved words, the
// description (a slot the game's data pointer takes, width, height, flags, levels), then the pixel
// data at +0x20.
struct TextureRecordDisc {
	UINT  key;          // 0x00
	UINT  reserved[3];  // 0x04
	UINT  unusedData;   // 0x10, where the Xbox's description kept the address of the data
	WORD  width;        // 0x14
	WORD  height;       // 0x16
	UINT  flags;        // 0x18
	UINT  levels;       // 0x1C
};
static_assert(sizeof(TextureRecordDisc) == 0x20, "TextureRecordDisc");
static_assert(offsetof(TextureRecordDisc, key) == 0x00, "TextureRecordDisc key");
static_assert(offsetof(TextureRecordDisc, unusedData) == 0x10, "TextureRecordDisc unusedData");
static_assert(offsetof(TextureRecordDisc, width) == 0x14, "TextureRecordDisc width");
static_assert(offsetof(TextureRecordDisc, height) == 0x16, "TextureRecordDisc height");
static_assert(offsetof(TextureRecordDisc, flags) == 0x18, "TextureRecordDisc flags");
static_assert(offsetof(TextureRecordDisc, levels) == 0x1C, "TextureRecordDisc levels");
// ---- END texture record ---------------------------------------------------------------------

// ---- BEGIN effect record (EffectModels.cpp) -------------------------------------------------
// ptcl*.dat: a count, then for each record a word and the record. The record is 0x66C bytes in the
// file, the first 0x658 of them data; the last 0x14 (texture key, model, sprites or mesh frames,
// an unused word, the next record) are slots the game fills, whatever the file holds there.
static const UINT EFFECT_FILE_STRIDE = 0x66C;
static const UINT EFFECT_FILE_DATA = 0x658;
// ---- END effect record ----------------------------------------------------------------------

// ---- BEGIN cache tables (CacheCarEndingFiles.cpp) -------------------------------------------
// CacheNN.tbl and DmCacheNN.tbl: the count and the offset of a table of count offsets, each the
// offset of a string, all from the start of the file.
struct CacheTableDisc {
	UINT count;   // 0x00
	UINT paths;   // 0x04, the offset of the offsets
};
static_assert(sizeof(CacheTableDisc) == 8, "CacheTableDisc");
static_assert(offsetof(CacheTableDisc, paths) == 4, "CacheTableDisc paths");
// ---- END cache tables -----------------------------------------------------------------------

#endif

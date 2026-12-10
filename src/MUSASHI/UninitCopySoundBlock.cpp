/* Jet2: std::_Uninit_copy of the sound buffers' blocks (0x0016CFB0), which Jet2Decomp names in
SoundBufferPlayback.cpp and does not define. The systems other than Windows link the game without the
original's code around it: each block is copied as it is into the memory at dest, and the end of the
copies is returned, as Dinkumware's does for a type with no constructor of its own.
*/

#include <new>
#include "CSoundBuffer.hpp"

SoundBlock * __cdecl _Uninit_copy(PtrIt<SoundBlock> first, PtrIt<SoundBlock> last, SoundBlock * dest, void * alloc, PtrCategory category) {
	for (SoundBlock * from = first.current; from != last.current; from++, dest++)
		new (dest) SoundBlock(*from);
	return dest;
}

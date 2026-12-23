// Between the renderer (gpu_vita.cpp) and the thread it is run on (gpu_thread.cpp)
#pragma once
#include "gpu.h"

namespace gpu {

// A device whose textures and geometry are made in two halves: the handle, which any thread may make and the game has
// at once, and what GL has of it
class Renderer : public Device {
public:
	virtual Texture * NewTexture(const TextureDesc & desc) = 0;
	virtual void Fill(Texture * texture, const TextureDesc & desc, const SubData * initial) = 0;
	virtual Geometry * NewGeometry(UINT stride, UINT vertexCount, UINT indexCount) = 0;
	virtual void Fill(Geometry * geometry, const float * vertices, const uint32_t * indices) = 0;
	void * owner = nullptr;   // the vtable of the game's object whose draw comes next, for JSRF_DRAWCOST
};

Device * OnAThread(Renderer * (*make)());   // the renderer made and run on a thread of its own

}  // namespace gpu

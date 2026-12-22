// The GPU under the Xbox device, on the Vita: a first shape of it over vitaGL, drawing nothing yet — enough for the
// game to start, mix its sound and move its clocks while the real renderer comes. The interface is host/gpu.h.
#include "gpu.h"

#include <vitaGL.h>

namespace gpu {

struct Texture {};
struct Shader {};
struct Geometry {};

namespace {

class Vita : public Device {
public:
	const char * Name() override { return "vitaGL"; }

	Texture * CreateTexture(const TextureDesc & desc, const SubData *) override { return new Texture; }
	void Release(Texture * texture) override { delete texture; }
	void ClearColour(Texture *, const float[], const RECT *, UINT) override {}
	void ClearDepth(Texture *, bool, bool, float, uint8_t) override {}
	void Copy(Texture *, Texture *) override {}
	bool Read(Texture *, std::vector<uint8_t> &, UINT &, UINT &) override { return false; }

	Shader * CreateShader(Stage, const std::string &, uint16_t) override { return nullptr; }
	bool ShaderCached(Stage, const std::string &) override { return false; }

	Geometry * CreateGeometry(const float *, UINT, UINT, const uint32_t *, UINT) override { return new Geometry; }
	void Release(Geometry * geometry) override { delete geometry; }

	void Submit(const Draw &) override {}

	UINT Samples(UINT wanted) override { return 1; }
	void EndFrame(Texture *, UINT, UINT) override {}
	void Present() override { vglSwapBuffers(GL_FALSE); }
	void SetVSync(bool) override {}
	void Resize(UINT, UINT) override {}
};

}  // namespace

Device * CreateVulkan(SDL_Window *, UINT, UINT) {
	static Vita device;
	return &device;
}

bool DisplayHdr(SDL_Window *, float * peak) {
	if (peak) *peak = 0.0f;
	return false;
}

}  // namespace gpu

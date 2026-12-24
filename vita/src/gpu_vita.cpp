// The GPU under the Xbox device, on the Vita: vitaGL — GL ES 1.00 on the SGX543. The interface is host/gpu.h.
//
// The game's HLSL arrives as source (host/shaders.cpp writes it); hlsl2glsl turns it to GLSL and says where each
// cbuffer member sits in the blob a draw sends, and the draw uploads what changed. The cbuffers are the only
// constants and the draws are always indexed, which keeps the GL side simple: one program per vertex+pixel pair,
// linked lazily when a pair first draws.
//
// The y: the HLSL already flips it (its ndc.y is 1 - the guest's), so the clip space it writes is GL's own and the
// picture stands upright in a GL framebuffer — with the winding that came with the flip, which is why the front
// is set to GL_CW. Viewports and scissors, which the game gives top-down, are the two places that still flip.
//
// Memory: textures are uploaded to vitaGL's own pools (DXT stays DXT — the SGX decodes it in hardware), so a
// texture costs its disc size twice: once in the game's arena, once here. The init (window_vita.cpp) sizes the
// pools with that in mind.
#include "gpu.h"
#include "gpu_thread.h"
#include "hlsl2glsl.h"
#include "shader_list.h"

#include <arm_neon.h>
#include <vitaGL.h>
#include <vitashark.h>
#include <psp2/display.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <utility>
#include <vector>

#include "host.h"

double HostSeconds();
extern "C" SceGxmContext * gxm_context;   // vitaGL's
void HostProfileFrame();
extern bool g_hostHalfRate;   // host/device.cpp
extern "C" uint32_t vsync_interval;   // vitaGL's own wait for the refresh

// How many pictures stayed on the screen for one refresh, two, three and more since it was last asked
static volatile unsigned s_shownFor[4];
void HostShownFor(unsigned shown[4]) { for (int i = 0; i < 4; i++) shown[i] = __atomic_exchange_n(&s_shownFor[i], 0, __ATOMIC_RELAXED); }
volatile float g_hostSlack = 0.006f;   // how long a picture was ready before the refresh that showed it, seconds (device.cpp)
// Called as each is put up, by the display's own thread. vitaGL's wait after it counts from the wait before and is
// over at once when a picture was late: the next was then put up within the same refresh, and one of the two was never
// seen. So the picture is put up here, and stays for the refreshes it should (vitaGL would put the same one up again
// after: a counter of frames, which counts those calls, showed twice as many as there were).
extern "C" int __real_sceDisplaySetFrameBuf(const SceDisplayFrameBuf * picture, SceDisplaySetBufSync when);
static bool s_showing;   // (from the first picture on, vitaGL's own putting up of each is left out)
extern "C" int __wrap_sceDisplaySetFrameBuf(const SceDisplayFrameBuf * picture, SceDisplaySetBufSync when) {
	return s_showing ? 0 : __real_sceDisplaySetFrameBuf(picture, when);
}
static void Showing(void * picture) {
	static int last;   // the refresh that showed the one before
	uint64_t ready = sceKernelGetProcessTimeWide();
	int least = g_hostHalfRate ? 2 : 1;
	for (int i = 0; i < least && sceDisplayGetVcount() - last < least - 1; i++) sceDisplayWaitVblankStart();
	SceDisplayFrameBuf up = {};
	up.size = sizeof up;
	up.base = picture;
	up.pitch = up.width = 960;
	up.height = 544;
	up.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	s_showing = true;
	__real_sceDisplaySetFrameBuf(&up, SCE_DISPLAY_SETBUF_NEXTFRAME);
	sceDisplayWaitVblankStart();
	g_hostSlack = float(sceKernelGetProcessTimeWide() - ready) * 1e-6f;
	int now = sceDisplayGetVcount(), stayed = now - last;
	last = now;
	__atomic_add_fetch(&s_shownFor[stayed <= 1 ? 0 : stayed > 4 ? 3 : stayed - 1], 1, __ATOMIC_RELAXED);
}

namespace gpu {

struct gpu::Texture {
	GLuint tex = 0;      // the GL texture; 0 for a depth surface, which has none
	GLuint fbo = 0;      // its framebuffer, made when it is first drawn to or cleared
	// A depth surface's clears: how many there were of each, and to what. vitaGL has a depth buffer for each colour
	// target and none of its own for a renderbuffer, so a clear is noted here, and made when a target is next drawn to
	// with this depth (ReadyDepth), which keeps whose depth it last had and which of its clears it has seen.
	UINT serial = 0, depthClears = 0, stencilClears = 0;
	float clearZ = 0;
	uint8_t clearStencil = 0;
	UINT depthOf = 0, depthSeen = 0, stencilSeen = 0;   // of a colour target
	GLuint width = 1, height = 1, depth = 1;
	GLenum target = GL_TEXTURE_2D;
	Format format = FORMAT_BGRA8;
	Kind kind = KIND_2D;
};

struct gpu::Shader {
	std::string text;    // its GLSL: what a linked program is kept in the cache by
	GLuint shader = 0;   // its number
	bool vertex = false;
	std::vector<hlsl2glsl::Constant> constants;
	uint16_t attributes = 0;
	bool vertexId = false;
	std::vector<hlsl2glsl::Texture> textures;   // what it samples, so LinkFor can bind and size them
};

struct gpu::Geometry {
	GLuint vbo = 0, ibo = 0;
	UINT stride = 0, vertexCount = 0, indexCount = 0;
	GLenum indexType = GL_UNSIGNED_SHORT;
};

namespace {

// A vertex and a pixel shader, linked: what GL draws with, and what to upload for each draw.
struct Linked {
	GLuint program = 0;
	struct Upload {
		GLint loc;
		uint32_t offset;
		uint32_t slots;
		bool matrix;
		bool pixel;   // from the pixel constants, else the vertex ones
		uint8_t * place;   // where vitaGL keeps it, or null: then it is given by glUniform (PlaceOf)
	};
	std::vector<Upload> uploads;
	std::vector<uint8_t> had[2];   // the vertex and the pixel constants it was last given
	GLint attr[16];
	GLint vertexId = -1;
	GLint slices[4] = { -1, -1, -1, -1 }, texel[4] = { -1, -1, -1, -1 };
};

const GLenum comparisons[8] = { GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS };
const GLenum blends[13] = { GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
                            GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR,
                            GL_SRC_ALPHA_SATURATE, GL_ONE, GL_ZERO };   // the last two: the constant factor, which
                                                            // the SGX has no way to blend by — it acts as white
const GLenum blendOps[5] = { GL_FUNC_ADD, GL_FUNC_SUBTRACT, GL_FUNC_REVERSE_SUBTRACT, GL_MIN, GL_MAX };
const GLenum stencilOps[8] = { GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, GL_INCR_WRAP, GL_DECR_WRAP };
const GLenum topologies[5] = { GL_POINTS, GL_LINES, GL_LINE_STRIP, GL_TRIANGLES, GL_TRIANGLE_STRIP };
const GLenum wraps[4] = { GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE };   // BORDER clamps

const char * SolidVertexSource =
	"precision highp float;\nattribute vec2 aPos;\nvoid main() { gl_Position = vec4(aPos, 0.0, 1.0); }\n";
const char * SolidFragmentSource =
	"precision highp float;\nuniform vec4 uColour;\nvoid main() { gl_FragColor = uColour; }\n";
const char * BlitVertexSource =
	"precision highp float;\nattribute vec2 aPos, aUv;\nvarying vec2 vUv;\n"
	"void main() { vUv = aUv; gl_Position = vec4(aPos, 0.0, 1.0); }\n";
const char * BlitFragmentSource =
	"precision highp float;\nvarying vec2 vUv;\nuniform sampler2D uTex;\n"
	"void main() { gl_FragColor = texture2D(uTex, vUv); }\n";

GLuint MakeProgram(const char * vertex, const char * fragment, const char * what) {
	auto compile = [&](GLenum type, const char * source) {
		GLuint sh = glCreateShader(type);
		glShaderSource(sh, 1, &source, nullptr);
		glCompileShader(sh);
		GLint ok = 0;
		glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
		if (!ok) {
			char log[2048];
			glGetShaderInfoLog(sh, sizeof log, nullptr, log);
			HostLog("vitaGL: %s %s: %s", what, type == GL_VERTEX_SHADER ? "vertex" : "fragment", log);
			glDeleteShader(sh);
			return (GLuint)0;
		}
		return sh;
	};
	GLuint vs = compile(GL_VERTEX_SHADER, vertex), fs = compile(GL_FRAGMENT_SHADER, fragment);
	if (!vs || !fs) return 0;
	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);
	glDeleteShader(vs);
	glDeleteShader(fs);
	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[2048];
		glGetProgramInfoLog(prog, sizeof log, nullptr, log);
		HostLog("vitaGL: %s link: %s", what, log);
		glDeleteProgram(prog);
		return 0;
	}
	return prog;
}

class Vita : public Renderer {
public:
	Vita() {
		// Shark's own words on a shader it refuses. vitaGL only runs the compiler at link time, so a bad shader
		// would otherwise come back as a null program and crash the linker with no word of what was wrong.
		shark_install_log_cb([](const char * msg, shark_log_level level, int line) {
			HostLog("shark %s%s%s line %d: %s", level == SHARK_LOG_ERROR ? "error" : "",
			        level == SHARK_LOG_WARNING ? "warning" : "", level == SHARK_LOG_INFO ? "note" : "", line, msg);
		});
		glFrontFace(GL_CCW);   // (D3D's front is clockwise, and the pictures are drawn upside down: see CreateShader)
		glDisable(GL_CULL_FACE);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);

		Said("as the renderer began");
		vglSetDisplayCallback(Showing);
		GLuint quad[16] = { 0 };
		glGenBuffers(1, &quad[0]);
		glBindBuffer(GL_ARRAY_BUFFER, quad[0]);
		const float corners[] = { -1, -1, 0, 0,  -1, 1, 0, 1,  1, -1, 1, 0,  1, 1, 1, 1,
		                          -1, -1, 0, 1,  -1, 1, 0, 0,  1, -1, 1, 1,  1, 1, 1, 0 };   // the second turned over
		glBufferData(GL_ARRAY_BUFFER, sizeof corners, corners, GL_STATIC_DRAW);
		quadVbo = quad[0];

		solid = MakeProgram(SolidVertexSource, SolidFragmentSource, "solid");
		blit = MakeProgram(BlitVertexSource, BlitFragmentSource, "blit");
		if (blit) {
			glUseProgram(blit);
			glUniform1i(glGetUniformLocation(blit, "uTex"), 0);
		}
		solidColour = solid ? glGetUniformLocation(solid, "uColour") : -1;
		solidPos = solid ? glGetAttribLocation(solid, "aPos") : -1;
		blitPos = blit ? glGetAttribLocation(blit, "aPos") : -1;
		blitUv = blit ? glGetAttribLocation(blit, "aUv") : -1;

		GLuint white[1] = { 0xFFFFFFFF };
		glGenTextures(1, &blank);
		glBindTexture(GL_TEXTURE_2D, blank);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	 GLint maxVertexUniform = 0, maxFragmentUniform = 0, maxTexture = 0, maxAttribs = 0;
		glGetIntegerv(GL_MAX_VERTEX_UNIFORM_VECTORS, &maxVertexUniform);
		glGetIntegerv(GL_MAX_FRAGMENT_UNIFORM_VECTORS, &maxFragmentUniform);
		glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexture);
		glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &maxAttribs);
		HostLog("vitaGL: %s, %s; uniforms %d vertex %d fragment, textures to %d, %d attributes",
		        (const char *)glGetString(GL_VERSION), (const char *)glGetString(GL_RENDERER),
		        maxVertexUniform, maxFragmentUniform, maxTexture, maxAttribs);
		Prepare();
	}

	const char * Name() override { return "vitaGL"; }

	// ---- textures ---------------------------------------------------------------------------------------------

	Texture * CreateTexture(const TextureDesc & d, const SubData * initial) override {
		Texture * t = NewTexture(d);
		Fill(t, d, initial);
		return t;
	}

	Texture * NewTexture(const TextureDesc & d) override {
		Texture * t = new Texture;
		t->serial = ++textureSerial;
		t->width = d.width;
		t->height = d.height;
		t->depth = d.depth;
		t->format = d.format;
		t->kind = d.kind;
		return t;
	}

	void Fill(Texture * t, const TextureDesc & d, const SubData * initial) override {
		Said("before a texture");
		// a depth surface: the target it is used with has the buffer itself (nothing of GL's: see Texture's depthClears)
		if (d.format == FORMAT_DEPTH) return;
		glGenTextures(1, &t->tex);
		t->target = d.kind == KIND_CUBE ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
		glBindTexture(t->target, t->tex);
		glTexParameteri(t->target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(t->target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(t->target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(t->target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		bool compressed = d.format >= FORMAT_BC1 && d.format <= FORMAT_BC3;
		UINT blockBytes = d.format == FORMAT_BC1 ? 8 : 16;
		GLenum internal = GL_RGBA8, format = GL_BGRA, type = GL_UNSIGNED_BYTE;
		if (compressed) internal = d.format == FORMAT_BC1 ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
		                 : d.format == FORMAT_BC2 ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
		else if (d.format == FORMAT_FLOAT16) internal = GL_RGBA16F, format = GL_RGBA, type = GL_HALF_FLOAT;
		UINT levels = d.generateMips ? 1 : d.levels;
		UINT faces = d.kind == KIND_CUBE ? 6 : 1;
		struct Blocks { std::vector<uint8_t> bytes; UINT wide, high; };
		std::vector<Blocks> blocks;
		for (UINT face = 0; face < faces; face++)
			for (UINT level = 0; level < levels; level++) {
				UINT w = std::max(d.width >> level, 1u), h = std::max(d.height >> level, 1u);
				UINT z = d.kind == KIND_3D ? std::max(d.depth >> level, 1u) : 1;
				GLenum faceTarget = d.kind == KIND_CUBE ? GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face) : t->target;
				const void * data = nullptr;
				std::vector<uint8_t> packed;
				if (initial && initial[face * levels + level].data) {
					const SubData & s = initial[face * levels + level];
					UINT rowBytes = compressed ? (w + 3) / 4 * blockBytes : w * 4;
					UINT rows = compressed ? (h + 3) / 4 : h;
					packed.resize(size_t(rowBytes) * rows * z);
					for (UINT k = 0; k < z; k++)
						for (UINT y = 0; y < rows; y++)
							memcpy(&packed[size_t(k) * rows * rowBytes + size_t(y) * rowBytes],
							       (const BYTE *)s.data + size_t(k) * s.slicePitch + size_t(y) * s.rowPitch, rowBytes);
					data = packed.data();
				}
				UINT texH = h * z;   // a 3D texture is its slices stacked in one tall 2D one
				// (vitaGL has the graphics chip put the blocks in their places, and for some textures it never does: they stay
				// zeros, all of them, and most of the HUD was such. The processor does it here, when they are all there.)
				bool ours = compressed && data && t->target == GL_TEXTURE_2D && !(d.width & (d.width - 1)) && !(d.height * d.depth & (d.height * d.depth - 1));
				if (compressed)
					glCompressedTexImage2D(faceTarget, level, internal, w, texH, 0, GLsizei(packed.size()), ours ? nullptr : data);
				if (ours) blocks.push_back({ std::move(packed), (w + 3) / 4, (texH + 3) / 4 });
				if (!compressed)
					glTexImage2D(faceTarget, level, GLint(internal), GLsizei(w), GLsizei(texH), 0, format, type, data);
			}
		if (uint8_t * to = blocks.empty() ? nullptr : (uint8_t *)vglGetTexDataPointer(GL_TEXTURE_2D))
			for (const Blocks & b : blocks) to = PlaceBlocks(to, b.bytes.data(), b.wide, b.high, blockBytes);
		if (d.generateMips) glGenerateMipmap(t->target);
		glBindTexture(t->target, 0);
		boundTex[0] = ~0u;   // (the next draw binds its own again)
		if (GLenum error = glGetError()) HostLog("vitaGL: texture %ux%u x%u kind %d format %d had error %04x", d.width, d.height, d.depth, d.kind, d.format, error);
	}

	// A level's blocks from rows to the chip's order: the bits of the column and the row by turns, the row's first, and
	// what the longer side has more of above them. Written from the first to the last, as that memory likes. Returns where the next level goes.
	static uint8_t * PlaceBlocks(uint8_t * to, const uint8_t * from, UINT wide, UINT high, UINT blockBytes) {
		UINT side = std::min(wide, high), count = wide * high, bits = 0;
		while (1u << bits < side) bits++;
		for (UINT i = 0; i < count; i++, to += blockBytes) {
			UINT x = 0, y = 0;
			for (UINT bit = 0; bit < bits; bit++) y |= (i >> bit * 2 & 1) << bit, x |= (i >> (bit * 2 + 1) & 1) << bit;
			UINT more = i >> bits * 2;
			if (wide > high) x += more << bits; else y += more << bits;
			const uint32_t * s = (const uint32_t *)(from + size_t(y * wide + x) * blockBytes);
			uint32_t * d = (uint32_t *)to;
			d[0] = s[0], d[1] = s[1];
			if (blockBytes == 16) d[2] = s[2], d[3] = s[3];
		}
		return to;
	}

	void Release(Texture * t) override {
		if (!t) return;
		if (waits) DrawWaiting();
		if (t->fbo) {
			// vitaGL gives a texture's memory back at once when nothing has read the texture for some frames, and does not
			// count its being drawn to: the chip was still drawing into it, over the lists the pool keeps between its
			// blocks, and the next target made fell over them (a resolution chosen in the middle of the game). So the
			// chip is done first, with the screen bound, so that no scene is left open on the target.
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			glFinish();
			stateKnown = false;
			glDeleteFramebuffers(1, &t->fbo);
		}
		if (t->tex) {
			for (int i = 0; i < 4; i++)
				if (boundTex[i] == t->tex) boundTex[i] = 0;
			glDeleteTextures(1, &t->tex);
		}
		delete t;
	}

	void ClearColour(Texture * target, const float rgba[4], const RECT * rects, UINT count) override {
		if (waits) DrawWaiting();
		if (!target->tex) return;
		stateKnown = false;
		glBindFramebuffer(GL_FRAMEBUFFER, TargetFbo(target));
		glViewport(0, 0, GLsizei(target->width), GLsizei(target->height));
		if (!rects) {
			Scissor(nullptr);   // (the last draw's: the whole target is cleared)
			glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
			glClearColor(rgba[0], rgba[1], rgba[2], rgba[3]);
			glClear(GL_COLOR_BUFFER_BIT);
			return;
		}
		for (UINT i = 0; i < count; i++) FillRect(target, rects[i], rgba);
	}

	void ClearDepth(Texture * target, bool depth, bool stencil, float z, uint8_t s) override {
		if (waits) DrawWaiting();
		if (depth) target->depthClears++, target->clearZ = z;
		if (stencil) target->stencilClears++, target->clearStencil = s;
	}

	void Copy(Texture * to, Texture * from) override {
		if (waits) DrawWaiting();
		bool larger = to->width > from->width;
		if (larger) Clock(0);
		glBindFramebuffer(GL_FRAMEBUFFER, TargetFbo(to));
		glViewport(0, 0, GLsizei(to->width), GLsizei(to->height));
		Scissor(nullptr);   // (the last draw's: the whole picture is copied)
		DrawQuad(from->tex, to->width == from->width && to->height == from->height ? GL_NEAREST : GL_LINEAR);
		if (larger) Clock(1);
	}

	bool Read(Texture * texture, std::vector<uint8_t> & pixels, UINT & width, UINT & height) override {
		glBindFramebuffer(GL_FRAMEBUFFER, TargetFbo(texture));
		width = texture->width;
		height = texture->height;
		glFinish();
		if (texture->format == FORMAT_FLOAT16) {
			std::vector<float> halfs(size_t(width) * height * 4);
			glReadPixels(0, 0, GLsizei(width), GLsizei(height), GL_RGBA, GL_FLOAT, halfs.data());
			FloatToBgra(halfs.data(), width * 16, width, height, pixels);
			return true;
		}
		// (straight from the texture's memory. glReadPixels has the graphics chip copy it, into memory of the game's heap,
		// which the chip has no access to: on the console it never came back.)
		pixels.resize(size_t(width) * height * 4);
		glBindTexture(GL_TEXTURE_2D, texture->tex);
		boundTex[0] = ~0u;
		const uint8_t * from = (const uint8_t *)vglGetTexDataPointer(GL_TEXTURE_2D);
		if (!from) return false;
		for (UINT y = 0; y < height; y++) memcpy(&pixels[size_t(y) * width * 4], from + size_t(y) * ((width + 7) & ~7u) * 4, width * 4);
		if (sceGxmTextureGetFormat(vglGetGxmTexture(GL_TEXTURE_2D)) != SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ARGB)
			for (size_t i = 0; i + 3 < pixels.size(); i += 4)   // RGBA to the BGRA the game reads
				std::swap(pixels[i], pixels[i + 2]);
		return true;
	}

	// ---- shaders ----------------------------------------------------------------------------------------------

	Shader * CreateShader(Stage stage, const std::string & source, uint16_t attributes) override {
		hlsl2glsl::Program p = hlsl2glsl::Translate(source, stage == STAGE_VERTEX);
		if (!p.ok) {
			HostLog("vitaGL: %s: %s", stage == STAGE_VERTEX ? "vertex shader" : "pixel shader", p.error.c_str());
			HostLog("---- HLSL ----\n%s---- GLSL ----\n%s", source.c_str(), p.glsl.c_str());
			return nullptr;
		}
		// Every picture is drawn upside down in GL's terms, so that its first row in memory is its top one, as D3D's is
		// and as the game expects when it samples a picture it has drawn. The screen turns it over (EndFrame).
		if (stage == STAGE_VERTEX) {
			// (before the last return, wherever on its line it is: past it, it was never done, and the boost's picture of the
			// frame before stood on its head)
			const size_t close = p.glsl.rfind('}');
			size_t end = p.glsl.rfind("return;");
			if (end == std::string::npos || p.glsl.find_first_not_of(" \t\n", end + 7) != close) end = close;
			p.glsl.insert(end, "\tgl_Position.y = -gl_Position.y;\n");
		}
		Shader * s = new Shader;
		static std::atomic<GLuint> made{ 0 };   // (a number of ours: GL has nothing of it until it is linked, LinkFor)
		s->shader = ++made;
		s->text = p.glsl;
		s->vertex = stage == STAGE_VERTEX;
		s->constants = p.constants;
		s->attributes = p.attributes;
		s->vertexId = p.vertexId;
		s->textures = p.textures;
		return s;
	}

	bool ShaderCached(Stage, const std::string &) override { return true; }   // (translated at once, on the thread that asks)

	// ---- geometry ---------------------------------------------------------------------------------------------

	Geometry * CreateGeometry(const float * vertices, UINT stride, UINT vertexCount, const uint32_t * indices,
	                          UINT indexCount) override {
		Geometry * g = NewGeometry(stride, vertexCount, indexCount);
		Fill(g, vertices, indices);
		return g;
	}

	Geometry * NewGeometry(UINT stride, UINT vertexCount, UINT indexCount) override {
		Geometry * g = new Geometry;
		g->stride = stride;
		g->vertexCount = vertexCount;
		g->indexCount = indexCount;
		return g;
	}

	void Fill(Geometry * g, const float * vertices, const uint32_t * indices) override {
		UINT stride = g->stride, vertexCount = g->vertexCount, indexCount = g->indexCount;
		if (indexCount) {
			glGenBuffers(1, &g->ibo);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g->ibo);
			if (vertexCount < 0x10000) {
				static std::vector<uint16_t> narrow;
				narrow.resize(indexCount);
				for (UINT i = 0; i < indexCount; i++) narrow[i] = uint16_t(indices[i]);
				glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizei(indexCount * 2), narrow.data(), GL_STATIC_DRAW);
				g->indexType = GL_UNSIGNED_SHORT;
			} else {
				glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizei(indexCount * 4), indices, GL_STATIC_DRAW);
				g->indexType = GL_UNSIGNED_INT;
			}
		}
		if (vertexCount && stride) {
			glGenBuffers(1, &g->vbo);
			glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
			glBufferData(GL_ARRAY_BUFFER, GLsizei(size_t(vertexCount) * stride), vertices, GL_STATIC_DRAW);
		}
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
		boundVbo = boundIbo = 0;
	}

	void Release(Geometry * g) override {
		if (!g) return;
		if (waits) DrawWaiting();
		if (g->vbo == boundVbo) boundVbo = 0;
		if (g->ibo == boundIbo) boundIbo = 0;
		if (g->vbo) glDeleteBuffers(1, &g->vbo);
		if (g->ibo) glDeleteBuffers(1, &g->ibo);
		delete g;
	}

	// ---- drawing ----------------------------------------------------------------------------------------------

	// The draws that wait (Draw::later), with their constants, which are the next draw's by the time they are drawn
	struct Waiting { Draw draw; std::vector<uint8_t> vertex, pixel; };
	std::vector<Waiting> waiting;
	size_t waits = 0;
	void DrawWaiting() {
		size_t count = waits;
		waits = 0;
		for (size_t i = 0; i < count; i++) DrawNow(waiting[i].draw);
	}

	void Submit(const Draw & r) override {
		if (r.later && r.geometry && waits < 16) {
			if (waiting.size() <= waits) waiting.emplace_back();
			Waiting & w = waiting[waits++];
			w.draw = r;
			w.vertex.assign((const uint8_t *)r.vertexConstants, (const uint8_t *)r.vertexConstants + r.vertexConstantBytes);
			w.pixel.assign((const uint8_t *)r.pixelConstants, (const uint8_t *)r.pixelConstants + r.pixelConstantBytes);
			w.draw.vertexConstants = w.vertex.data();
			w.draw.pixelConstants = w.pixel.data();
			return;
		}
		if (waits && (r.state.blendEnable || r.colour != waiting[0].draw.colour)) DrawWaiting();
		DrawNow(r);
	}

	// JSRF_PROFILE: which part of handing a draw to the chip takes the time, in the log every five seconds
	enum Part { PART_TARGET, PART_STATE, PART_TEXTURES, PART_CONSTANTS, PART_STREAMED, PART_ATTRIBUTES, PART_DRAW, PARTS };
	uint32_t partAt = 0, partSpent[PARTS] = {}, partDraws = 0, partStreamed = 0;
	const bool parts = getenv("JSRF_PROFILE") != nullptr;
	void Spent(Part part) {
		if (!parts) return;
		uint32_t now = sceKernelGetProcessTimeLow();
		partSpent[part] += now - partAt;
		partAt = now;
	}
	void SayParts() {
		static double last;
		if (!parts || HostSeconds() - last < 5) return;
		last = HostSeconds();
		float n = std::max(partDraws, 1u);
		HostLog("profile: us a draw of %u (%u streamed): program and target %.1f, state %.1f, textures %.1f, constants %.1f, streamed %.1f, attributes %.1f, draw %.1f", partDraws, partStreamed,
		        partSpent[0] / n, partSpent[1] / n, partSpent[2] / n, partSpent[3] / n, partSpent[4] / n, partSpent[5] / n, partSpent[6] / n);
		memset(partSpent, 0, sizeof partSpent), partDraws = partStreamed = 0;
	}

	void DrawNow(const Draw & r) {
		if (parts) partAt = sceKernelGetProcessTimeLow(), partDraws++, partStreamed += !r.geometry;
		if (!r.colour || !r.vertexShader || !r.pixelShader) return;
		RECT s = r.scissor;
		s.left = std::max(s.left, LONG(0));
		s.top = std::max(s.top, LONG(0));
		s.right = std::min(s.right, (LONG)r.colour->width);
		s.bottom = std::min(s.bottom, (LONG)r.colour->height);
		UINT indexCount = r.geometry ? r.geometry->indexCount : r.indexCount;
		if (kind == 10) indexCount = std::min(indexCount, 3u);
		if (s.right <= s.left || s.bottom <= s.top || !indexCount) return;
		if (kind) {   // JSRF_KINDS=1 (Clock)
			const State & k = r.state;
			bool textured = r.textures[0] && r.textures[0]->tex;
			if ((kind == 1 && !textured) || (kind == 2 && k.stencilEnable) || (kind == 3 && k.blendEnable) ||
			    (kind == 4 && !k.blendEnable) || (kind == 5 && !r.geometry) || kind == 6) return;
			if (kind >= 7) s = { s.left, s.top, std::min(s.right, s.left + 8), std::min(s.bottom, s.top + 8) };
		}
		if (costing) {   // JSRF_DRAWCOST=1 (Cost)
			int index = drawnNow++;
			if (index >= drawLimit) return;
			if (index == drawLimit - 1) {
				Texture * t0 = r.textures[0], * t1 = r.textures[1];
				snprintf(lastDraw, sizeof lastDraw, "%08x %u indices %u vertices%s%s%s%s tex %ux%u f%d + %ux%u f%d ps %u", (unsigned)(uintptr_t)owner, indexCount,
				         r.geometry ? r.geometry->vertexCount : r.vertexCount, r.state.blendEnable ? " blended" : "", r.state.stencilEnable ? " stencil" : "",
				         r.state.writeMask ? "" : " colourless", r.geometry ? "" : " streamed", t0 ? t0->width : 0, t0 ? t0->height : 0, t0 ? t0->format : 0,
				         t1 ? t1->width : 0, t1 ? t1->height : 0, t1 ? t1->format : 0, r.pixelShader->shader);
			}
		}
		Linked * l = LinkFor(r.vertexShader, r.pixelShader);
		if (!l) return;
		if (l->program != boundProgram) {
			glUseProgram(l->program);
			boundProgram = l->program;
		}

		glBindFramebuffer(GL_FRAMEBUFFER, TargetFbo(r.colour));
		if (r.depth) ReadyDepth(r.colour, r.depth);

		glViewport(GLint(r.viewport[0]), GLint(r.viewport[1]), GLint(r.viewport[2]), GLint(r.viewport[3]));
		Scissor(s.left == 0 && s.top == 0 && s.right == (LONG)r.colour->width && s.bottom == (LONG)r.colour->height ? nullptr : &s);
		Spent(PART_TARGET);
		// (most draws are drawn as the one before)
		if (stateKnown && appliedRef == r.stencilRef && appliedDepth == !!r.depth && !memcmp(&applied, &r.state, sizeof applied))
			goto stated;
		stateKnown = true;
		applied = r.state;
		appliedRef = r.stencilRef;
		appliedDepth = !!r.depth;
		ApplyState(r);
		if (!r.depth) {   // (the target's buffer is there all the same, and is some other draw's)
			glDisable(GL_DEPTH_TEST);
			glDisable(GL_STENCIL_TEST);
			glDepthMask(GL_FALSE);
		}
	stated:
		Spent(PART_STATE);

		for (int i = 0; i < 4; i++) {
			glActiveTexture(GL_TEXTURE0 + i);
			Texture * t = r.textures[i];
			GLuint tex = t && t->tex ? t->tex : blank;
			GLenum target = t && t->kind == KIND_CUBE ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
			if (boundTex[i] != tex) {
				glBindTexture(target, tex);
				boundTex[i] = tex;
				boundSampler[i][0] = ~0;   // make it apply the sampler again
			}
			if (t) {
				if (memcmp(boundSampler[i], &r.samplers[i], sizeof(Sampler)) != 0) {
					memcpy(boundSampler[i], &r.samplers[i], sizeof(Sampler));
					ApplySampler(target, r.samplers[i]);
				}
				if (l->slices[i] >= 0) {
					glUniform1f(l->slices[i], GLfloat(t->depth));
					glUniform1f(l->texel[i], 1.0f / GLfloat(t->height));
				}
			}
		}
		glActiveTexture(GL_TEXTURE0);
		Spent(PART_TEXTURES);

		UploadStage(l, r.vertexConstants, r.vertexConstantBytes, false);
		UploadStage(l, r.pixelConstants, r.pixelConstantBytes, true);
		Spent(PART_CONSTANTS);

		GLuint vbo = 0, ibo = 0;
		UINT stride = r.stride;
		if (r.geometry) {
			vbo = r.geometry->vbo;
			ibo = r.geometry->ibo;
			stride = r.geometry->stride;
		} else {
			if (!dynVbo) glGenBuffers(1, &dynVbo);
			if (!dynIbo) glGenBuffers(1, &dynIbo);
			vbo = dynVbo;
			ibo = dynIbo;
			glBindBuffer(GL_ARRAY_BUFFER, vbo);
			glBufferData(GL_ARRAY_BUFFER, GLsizei(size_t(r.vertexCount) * r.stride), r.vertices, GL_DYNAMIC_DRAW);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizei(size_t(r.indexCount) * 4), r.indices, GL_DYNAMIC_DRAW);
		}
		if (vbo != boundVbo) glBindBuffer(GL_ARRAY_BUFFER, vbo), boundVbo = vbo;
		if (ibo != boundIbo) glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo), boundIbo = ibo;

		Spent(PART_STREAMED);
		uint16_t attributes = r.vertexShader->attributes;
		int want = 0;
		for (int i = 0, dense = 0; i < 16; i++) {
			if (!(attributes & (1 << i))) continue;
			GLint loc = l->attr[i];
			if (loc < 0) {   // one the program does not use: its place in the vertex is there all the same
				dense++;
				continue;
			}
			glEnableVertexAttribArray(GLuint(loc));
			if (kind == 9 && i) { glDisableVertexAttribArray(GLuint(loc)); dense++; continue; }
			glVertexAttribPointer(GLuint(loc), kind != 8 ? 4 : i == 0 ? 3 : i >= 9 ? 2 : 4, GL_FLOAT, GL_FALSE, GLint(stride), (const void *)(uintptr_t)(dense * 16));
			want |= 1 << loc;
			dense++;
		}
		if (l->vertexId >= 0) {
			EnsureRamp(r.geometry ? r.geometry->vertexCount : r.vertexCount);
			glBindBuffer(GL_ARRAY_BUFFER, ramp);
			glEnableVertexAttribArray(GLuint(l->vertexId));
			glVertexAttribPointer(GLuint(l->vertexId), 1, GL_FLOAT, GL_FALSE, 0, nullptr);
			want |= 1 << l->vertexId;
			glBindBuffer(GL_ARRAY_BUFFER, vbo);
		}
		for (int b = 0; b < 16; b++)
			if ((enabled & ~want) & (1 << b)) glDisableVertexAttribArray(GLuint(b));
		enabled = want;

		Said("before a draw");
		Spent(PART_ATTRIBUTES);
		// (a draw of no colour is one of depth and stencil alone: the chip is told so. With a pixel shader that writes
		// nothing it is taken for a solid surface, and hides whatever it is in front of.)
		if (!r.state.writeMask) sceGxmSetFrontFragmentProgramEnable(gxm_context, SCE_GXM_FRAGMENT_PROGRAM_DISABLED);
		const bool counted = r.counted && BeginCount(r.colour->height);
		glDrawElements(topologies[r.state.topology], GLint(indexCount),
		               r.geometry ? r.geometry->indexType : GL_UNSIGNED_INT, nullptr);
		if (counted) glEndQuery(GL_SAMPLES_PASSED);
		if (!r.state.writeMask) sceGxmSetFrontFragmentProgramEnable(gxm_context, SCE_GXM_FRAGMENT_PROGRAM_ENABLED);
		Said("at a draw");
		Spent(PART_DRAW);
	}

	// The counted draws (Draw::counted). The chip counts, and is asked frames later, when it is done with the scene the
	// draw was in: waited for, it would end the scene there and stand still. So there are several, taken in turn, and
	// one is used again only once it has been read.
	struct Count { GLuint query = 0; UINT height = 0; bool out = false; };
	Count counts[6];
	uint32_t countNext = 0, countRead = 0, countFrames = 0;
	std::atomic<float> seen{ -1 };
	float Seen() override { return seen.load(); }
	bool BeginCount(UINT height) {
		Count & c = counts[countNext % 6];
		if (c.out) return false;
		if (!c.query) glGenQueries(1, &c.query);
		if (!c.query) return false;
		c.height = height;
		c.out = true;
		countNext++;
		glBeginQuery(GL_SAMPLES_PASSED, c.query);
		return true;
	}
	void ReadCounts() {
		countFrames++;
		for (; countRead != countNext; countRead++) {
			Count & c = counts[countRead % 6];
			GLuint done = GL_FALSE, pixels = 0;
			glGetQueryObjectuiv(c.query, GL_QUERY_RESULT_AVAILABLE, &done);
			if (!done) break;
			glGetQueryObjectuiv(c.query, GL_QUERY_RESULT, &pixels);
			c.out = false;
			seen = float(pixels) / float(c.height * c.height);
			countFrames = 0;
			static unsigned said;
			if (said < 8) said++, HostLog("vitaGL: a counted draw had %u pixels seen of a picture %u high", pixels, c.height);
		}
		if (countFrames > 10) seen = -1;
	}

	void EndFrame(Texture * back, UINT pictureWidth, UINT pictureHeight) override {
		if (waits) DrawWaiting();
		ReadCounts();
		SayParts();
		Clock(2);
		Cost();
		stateKnown = false;
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glViewport(0, 0, 960, 544);
		Scissor(nullptr);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_STENCIL_TEST);
		glDisable(GL_BLEND);
		glDepthMask(GL_FALSE);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		if (back && back->tex) {
			float scale = std::min(960.0f / pictureWidth, 544.0f / pictureHeight);
			UINT w = UINT(pictureWidth * scale), h = UINT(pictureHeight * scale);
			UINT x = (960 - w) / 2, y = (544 - h) / 2;
			glViewport(GLint(x), GLint(544 - y - h), GLsizei(w), GLsizei(h));
			DrawQuad(back->tex, GL_LINEAR, true);
		}
	}

	// JSRF_GPUTIME=1 (a test): how long the graphics chip is at each part of a frame after the last of it was given to
	// it: the scene before its enlarging, the enlarging, what is drawn over it, and the picture put on the screen
	// JSRF_DRAWCOST=seconds (a test): from then on what each draw of the frame costs the graphics chip: the frame is
	// drawn up to its first draw, its second and so on, a few times each, and what each adds is said, with whose it is
	bool costing = false;
	int drawnNow = 0, drawLimit = 0;
	char lastDraw[200] = "";
	void Cost() {
		static const double start = getenv("JSRF_DRAWCOST") ? atof(getenv("JSRF_DRAWCOST")) : 0;
		if (start <= 0 || (!costing && HostSeconds() < start) || costed) return;
		static double least = 1, before = 0;
		static int times;
		if (!costing) { costing = true, drawLimit = 0, drawnNow = 0; return; }
		double from = HostSeconds();
		glFinish();
		least = std::min(least, HostSeconds() - from);
		int drawn = drawnNow;
		drawnNow = 0;
		if (++times < 4) return;
		if (!drawLimit) HostLog("cost: HostProfileFrame() is at %08x", (unsigned)(uintptr_t)&HostProfileFrame & ~1u);
		HostLog("cost: %d %.3f ms (%.2f so far) %s", drawLimit, (least - before) * 1000, least * 1000, drawLimit ? lastDraw : "nothing drawn");
		before = least, least = 1, times = 0;
		if (++drawLimit > drawn) costing = false, costed = true, HostLog("cost: that is all of them");
	}
	bool costed = false;

	int kind = 0;
	void Clock(int part) {
		static const bool timed = getenv("JSRF_GPUTIME") && atoi(getenv("JSRF_GPUTIME"));
		if (!timed) return;
		static double spent[4];
		static int count;
		double from = HostSeconds();
		glFinish();
		spent[part] += HostSeconds() - from;
		if (part == 3 && ++count == 15) {
			HostLog("   the graphics chip, ms a frame: scene %.1f, enlarging %.1f, over it %.1f, to the screen %.1f", spent[0] / 15 * 1000, spent[1] / 15 * 1000, spent[2] / 15 * 1000, spent[3] / 15 * 1000);
			static const char * const kinds[] = { "all", "all but the untextured", "all but the stencil's", "all but the blended", "all but the solid", "all but the streamed", "none", "all, in 8 pixels by 8: the vertices alone",
				"the vertices, their attributes shorter", "the vertices, their first attribute alone", "of each draw one triangle" };
			HostLog("   (drawn: %s)", kinds[kind]);
			static const bool each = getenv("JSRF_KINDS") != nullptr;   // each kind of draw left out in turn, to see what it costs
			if (each) {   // (JSRF_KINDS=0,7,10: those by turns)
				static std::vector<int> turns;
				static size_t turn;
				if (turns.empty()) for (const char * at = getenv("JSRF_KINDS"); at && *at; at = strchr(at, ',') ? strchr(at, ',') + 1 : nullptr) turns.push_back(std::clamp(atoi(at), 0, 10));
				kind = turns[turn++ % turns.size()];
			}
			memset(spent, 0, sizeof spent), count = 0;
		}
	}

	void Present() override {
		Clock(3);
		vsync_interval = 0;   // (Showing waits)
		vglSwapBuffers(GL_FALSE);   // (what it asks is whether a dialog of the system's is up, not whether to wait for a blank)
	}
	void SetVSync(bool on) override { vglWaitVblankStart(on ? GL_TRUE : GL_FALSE); }   // (vitaGL's own setting is on)
	void Resize(UINT, UINT) override {}
	UINT Samples(UINT) override { return 1; }

private:
	UINT textureSerial = 0;
	GLuint depthStencil = 0;   // the one renderbuffer (TargetFbo)
	GLuint blank = 0, quadVbo = 0, solid = 0, blit = 0, ramp = 0;
	GLuint rampCount = 0;
	GLint solidColour = -1, solidPos = -1, blitPos = -1, blitUv = -1;
	GLuint boundProgram = ~0u, boundVbo = ~0u, boundIbo = ~0u;
	GLuint boundTex[4] = { 0, 0, 0, 0 };
	char boundSampler[4][sizeof(Sampler)];
	int enabled = 0;
	GLuint dynVbo = 0, dynIbo = 0;
	std::map<std::pair<GLuint, GLuint>, Linked *> linked;

	GLuint TargetFbo(Texture * t) {
		if (!t->fbo) {
			glGenFramebuffers(1, &t->fbo);
			glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->tex, 0);
			// Its depth and stencil, once and for good: a renderbuffer to vitaGL is only the wish for a stencil, and
			// each time one is attached the target's buffer is thrown away and another made (attached at every change
			// of target, as elsewhere, that was all of the video memory in ten seconds).
			if (!depthStencil) {
				glGenRenderbuffers(1, &depthStencil);
				glBindRenderbuffer(GL_RENDERBUFFER, depthStencil);
				glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, t->width, t->height);
			}
			glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthStencil);
			if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
				HostLog("vitaGL: framebuffer of a %ux%u target is not complete", t->width, t->height);
		}
		return t->fbo;
	}

	// The part of the target that is drawn to; null: all of it. Each time vitaGL is told, the same as before or not, it
	// covers the whole target with a mask before the next draw. Told at every draw, that was more than half of the
	// graphics chip's frame: it is told when it changes, and has no scissor at all where nothing is to be cut.
	bool scissored = false;
	RECT scissor = {};
	void Scissor(const RECT * s) {
		if (!s) {
			if (scissored) glDisable(GL_SCISSOR_TEST), scissored = false;
			return;
		}
		if (scissored && !memcmp(&scissor, s, sizeof scissor)) return;
		if (!scissored) glEnable(GL_SCISSOR_TEST), scissored = true;
		scissor = *s;
		glScissor(s->left, s->top, GLint(s->right - s->left), GLint(s->bottom - s->top));
	}

	// The bound target's depth buffer, as the depth surface it is drawn to with was last cleared
	void ReadyDepth(Texture * colour, const Texture * depth) {
		bool other = colour->depthOf != depth->serial;   // (another surface's: what was in it is not this one's)
		GLbitfield clear = (other || colour->depthSeen != depth->depthClears ? GL_DEPTH_BUFFER_BIT : 0) |
		                   (other || colour->stencilSeen != depth->stencilClears ? GL_STENCIL_BUFFER_BIT : 0);
		if (!clear) return;
		stateKnown = false;
		colour->depthOf = depth->serial;
		colour->depthSeen = depth->depthClears;
		colour->stencilSeen = depth->stencilClears;
		Scissor(nullptr);
		glDepthMask(GL_TRUE);
		glStencilMask(0xFF);
		glClearDepthf(depth->clearZ);
		glClearStencil(depth->clearStencil);
		glClear(clear);
	}

	// What GL has had an error at since it was last asked, said where it was found: the error stays until it is asked
	// for, and would be laid at the door of whatever asks next.
	static void Said(const char * where) {
		static int said;
		if (GLenum error = glGetError()) if (said < 40) said++, HostLog("vitaGL: error %04x, found %s", error, where);
	}

	void ApplySampler(GLenum target, const Sampler & s) {
		GLenum minFilter;
		if (s.maxLod == 0) minFilter = s.minLinear ? GL_LINEAR : GL_NEAREST;   // the first level only
		else if (s.mipLinear) minFilter = s.minLinear ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR;
		else minFilter = s.minLinear ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST;
		glTexParameteri(target, GL_TEXTURE_MIN_FILTER, minFilter);
		glTexParameteri(target, GL_TEXTURE_MAG_FILTER, s.magLinear ? GL_LINEAR : GL_NEAREST);
		glTexParameteri(target, GL_TEXTURE_WRAP_S, wraps[s.address[0] & 3]);
		glTexParameteri(target, GL_TEXTURE_WRAP_T, wraps[s.address[1] & 3]);
		glTexParameterf(target, GL_TEXTURE_LOD_BIAS, s.lodBias);
		if (s.anisotropic && s.maxAnisotropy > 1) glTexParameterf(target, GL_TEXTURE_MAX_ANISOTROPY_EXT, s.maxAnisotropy);
	}

	State applied = {};           // what ApplyState last set, while stateKnown: a clear or a quad sets things of its own
	decltype(Draw::stencilRef) appliedRef = {};
	bool appliedDepth = false, stateKnown = false;
	void ApplyState(const Draw & r) {
		const State & s = r.state;
		if (s.blendEnable) {
			glEnable(GL_BLEND);
			glBlendFuncSeparate(blends[s.srcColour % 13], blends[s.dstColour % 13],
			                    blends[s.srcAlpha % 13], blends[s.dstAlpha % 13]);
			glBlendEquationSeparate(blendOps[s.blendOp % 5], blendOps[s.blendOp % 5]);
		} else glDisable(GL_BLEND);
		glColorMask(s.writeMask & 1, s.writeMask & 2, s.writeMask & 4, s.writeMask & 8);
		if (s.depthEnable) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
		glDepthFunc(comparisons[s.depthFunc & 7]);
		glDepthMask(s.depthWrite);
		if (s.stencilEnable) glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST);
		glStencilFunc(comparisons[s.stencilFunc & 7], r.stencilRef, s.stencilRead);
		glStencilOp(stencilOps[s.stencilFail & 7], stencilOps[s.stencilDepthFail & 7], stencilOps[s.stencilPass & 7]);
		if (s.cull == CULL_NONE) glDisable(GL_CULL_FACE);
		else {
			glEnable(GL_CULL_FACE);
			glCullFace(s.cull == CULL_FRONT ? GL_FRONT : GL_BACK);
		}
		glPolygonMode(GL_FRONT_AND_BACK, s.wireframe ? GL_LINE : GL_FILL);
		if (s.depthBias) {
			glEnable(GL_POLYGON_OFFSET_FILL);
			glPolygonOffset(0.0f, GLfloat(s.depthBias));
		} else glDisable(GL_POLYGON_OFFSET_FILL);
	}

	// GL keeps a program's constants while others are drawn with, so what a program was last given is kept with it, and
	// it is given what has changed since: of the world's draws mostly a matrix or two. (Given everything at each change
	// of program, this was half of what a draw cost the processor.)
	static void UploadStage(Linked * l, const void * constants, UINT bytes, bool pixel) {
		std::vector<uint8_t> & had = l->had[pixel];
		const bool all = had.size() != bytes;
		bool byName = false;
		const Linked::Upload * changed = nullptr;
		for (const Linked::Upload & u : l->uploads) {
			if (u.pixel != pixel || u.loc < 0 || size_t(u.offset) + size_t(u.slots) * 16 > bytes) continue;
			const uint8_t * at = (const uint8_t *)constants + u.offset;
			if (u.place) {
				if (Bring(u.place, at, u.slots)) changed = &u;
				continue;
			}
			byName = true;
			if (!all && !memcmp(&had[u.offset], at, size_t(u.slots) * 16)) continue;
			if (u.matrix) glUniformMatrix4fv(u.loc, GLint(u.slots / 4), GL_FALSE, (const float *)at);
			else glUniform4fv(u.loc, GLint(u.slots), (const float *)at);
		}
		// (one of them the usual way as well: by that vitaGL knows that there is something to send)
		if (changed || all) {
			for (const Linked::Upload & u : l->uploads)
				if (all ? u.pixel == pixel && u.place && size_t(u.offset) + size_t(u.slots) * 16 <= bytes : &u == changed) {
					glUniform4fv(u.loc, 1, (const float *)((const uint8_t *)constants + u.offset));
					break;
				}
		}
		if (all) had.resize(bytes);
		if (byName) memcpy(had.data(), constants, bytes);
	}

	// Copies rows of four numbers, and says whether any was another
	static bool Bring(uint8_t * to, const uint8_t * from, uint32_t rows) {
		uint32x4_t other = vdupq_n_u32(0);
		for (; rows >= 4; rows -= 4, to += 64, from += 64) {
			__builtin_prefetch(from + 128);
			const uint32x4x2_t a = { vld1q_u32((const uint32_t *)from), vld1q_u32((const uint32_t *)(from + 16)) };
			const uint32x4x2_t b = { vld1q_u32((const uint32_t *)(from + 32)), vld1q_u32((const uint32_t *)(from + 48)) };
			other = vorrq_u32(other, vorrq_u32(veorq_u32(a.val[0], vld1q_u32((uint32_t *)to)), veorq_u32(a.val[1], vld1q_u32((uint32_t *)(to + 16)))));
			other = vorrq_u32(other, vorrq_u32(veorq_u32(b.val[0], vld1q_u32((uint32_t *)(to + 32))), veorq_u32(b.val[1], vld1q_u32((uint32_t *)(to + 48)))));
			vst1q_u32((uint32_t *)to, a.val[0]), vst1q_u32((uint32_t *)(to + 16), a.val[1]);
			vst1q_u32((uint32_t *)(to + 32), b.val[0]), vst1q_u32((uint32_t *)(to + 48), b.val[1]);
		}
		for (; rows; rows--, to += 16, from += 16) {
			const uint32x4_t a = vld1q_u32((const uint32_t *)from);
			other = vorrq_u32(other, veorq_u32(a, vld1q_u32((uint32_t *)to)));
			vst1q_u32((uint32_t *)to, a);
		}
		const uint32x2_t half = vorr_u32(vget_low_u32(other), vget_high_u32(other));
		return (vget_lane_u32(half, 0) | vget_lane_u32(half, 1)) != 0;
	}

	// vitaGL's number of a constant is where its own note of it is, subtracted from nothing; and the note says where the
	// constant is kept until a draw sends them all (custom_shaders.c: uniform, get_uniform_from_ptr). Written there at
	// once, a draw's constants are looked at once and copied once, where they were compared twice and copied twice: they
	// were nearly half of what a draw cost this thread. Only what is rows of four whole numbers in one of the two
	// stages is; anything else is null here, and goes as GL has it. (JSRF_UNIFORMS=1: all of it does)
	static uint8_t * PlaceOf(GLint location, uint32_t & rows, bool pixel) {
		static const bool asGl = getenv("JSRF_UNIFORMS") && atoi(getenv("JSRF_UNIFORMS"));
		struct Note { const SceGxmProgramParameter * parameter; uint8_t * pixels, * vertices; };
		if (!location || location == -1) return nullptr;
		const Note * note = (const Note *)(0 - (uintptr_t)location);
		if (!note->parameter) return nullptr;
		// (an array is as long as the last of it the shader reads, and vitaGL writes as much as it is given: all eight
		// lights of a shader that reads one went over whatever is behind them)
		rows = std::min(rows, std::max(sceGxmProgramParameterGetArraySize(note->parameter), 1u));
		if (asGl || !!note->pixels == !!note->vertices || !!note->pixels != pixel) return nullptr;
		if (sceGxmProgramParameterGetCategory(note->parameter) != SCE_GXM_PARAMETER_CATEGORY_UNIFORM ||
		    sceGxmProgramParameterGetType(note->parameter) != SCE_GXM_PARAMETER_TYPE_F32 ||
		    sceGxmProgramParameterGetComponentCount(note->parameter) != 4 || sceGxmProgramParameterGetArraySize(note->parameter) < rows) return nullptr;
		return pixel ? note->pixels : note->vertices;
	}

	// The programs, compiled, are kept in shaders\, as the other renderers' are: Sony's compiler takes a second or more
	// for each, half a minute for the title's. In front of each its length, so that one half written is not used.
	static std::wstring ProgramPath(const std::string & vs, const std::string & ps) {
		return ShaderCachePath(vs + "\n----\n" + ps, "vitagl", 2);
	}
	static const DWORD PROGRAM_MARK = 0x31504756;   // "VGP1"

	bool LoadProgram(GLuint prog, const std::string & vs, const std::string & ps) {
		HANDLE file = CreateFileW(ProgramPath(vs, ps).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
		if (file == INVALID_HANDLE_VALUE) return false;
		DWORD size = GetFileSize(file, nullptr), got = 0;
		std::vector<DWORD> bytes(size / 4 + 1);
		bool whole = size > 8 && size < 4 << 20 && ReadFile(file, bytes.data(), size, &got, nullptr) && got == size &&
		             bytes[0] == PROGRAM_MARK && bytes[1] == size - 8;
		CloseHandle(file);
		if (whole) glProgramBinary(prog, 0, &bytes[2], GLsizei(size - 8));
		return whole;
	}

	void SaveProgram(GLuint prog, const std::string & vs, const std::string & ps) {
		GLint ok = 0;
		glGetProgramiv(prog, GL_LINK_STATUS, &ok);
		if (!ok) return;
		std::vector<DWORD> bytes((512 << 10) / 4);   // (vitaGL does not say how much it will be; the largest are some 10 KB)
		GLsizei size = 0;
		GLenum format = 0;
		glGetProgramBinary(prog, GLsizei(bytes.size() * 4 - 8), &size, &format, &bytes[2]);
		if (size <= 0) return;
		bytes[0] = PROGRAM_MARK;
		bytes[1] = DWORD(size);
		HANDLE file = CreateFileW(ProgramPath(vs, ps).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
		if (file == INVALID_HANDLE_VALUE) return;
		DWORD put = 0;
		WriteFile(file, bytes.data(), DWORD(size) + 8, &put, nullptr);
		CloseHandle(file);
	}

	// What the vertex shader sends and this pixel shader does not read is not sent: every vertex's is written to memory
	// and read back for every triangle, and most draws read one of the four coordinates. The vertex shader keeps it as
	// a variable of its own, which the compiler then finds unused with all that makes it.
	static void Trim(std::string & vertex, std::string & pixel) {
		for (size_t at = 0; (at = pixel.find("varying ", at)) != std::string::npos;) {
			size_t end = pixel.find(";\n", at), name = pixel.rfind(' ', end) + 1;
			std::string line = pixel.substr(at, end + 2 - at), what = pixel.substr(name, end - name);
			bool read = false;
			for (size_t use = end; !read && (use = pixel.find(what, use)) != std::string::npos; use += what.size())
				read = !isalnum((unsigned char)pixel[use + what.size()]) && pixel[use + what.size()] != '_';
			size_t sent = vertex.find(line), body = vertex.find("void main() {");
			if (read || sent == std::string::npos || body == std::string::npos) { at = end; continue; }
			pixel.erase(at, line.size());
			vertex.insert(body + 13, "\n\t" + line.substr(8, line.size() - 9));
			vertex.erase(sent, line.size());
		}
	}

	void CompileProgram(GLuint prog, const std::string & vs, const std::string & ps) {
		double from = HostSeconds();
		std::string vertex = vs, pixel = ps;
		Trim(vertex, pixel);
		// (the colours in halves, which the pixel processor works on two at a time; the coordinates stay whole)
		size_t body = pixel.find("void main() {");
		for (size_t at = body; body != std::string::npos && (at = pixel.find("\tvec4 ", at)) != std::string::npos; at += 6) pixel.replace(at + 1, 4, "half4");
		static int shown;
		if (getenv("JSRF_SHADERS") && shown++ < 6) HostLog("---- vertex\n%s\n---- pixel\n%s", vertex.c_str(), pixel.c_str());
		GLuint both[2] = { glCreateShader(GL_VERTEX_SHADER), glCreateShader(GL_FRAGMENT_SHADER) };
		const char * texts[2] = { vertex.c_str(), pixel.c_str() };
		for (int i = 0; i < 2; i++) {
			glShaderSource(both[i], 1, &texts[i], nullptr);
			glCompileShader(both[i]);
			glAttachShader(prog, both[i]);
		}
		glLinkProgram(prog);
		for (GLuint made : both) glDeleteShader(made);
		SaveProgram(prog, vs, ps);
		HostLog("a pair of shaders compiled in %.0f ms", (HostSeconds() - from) * 1000);
	}

	// At the first start, before the game's: the shaders of the list that comes with it (shader_list.h) are compiled, each
	// of which would otherwise stop the game for a second or more when it is first drawn with. Those the card has already
	// are left as they are, so that a start broken off goes on where it was, and a new version compiles only what is new
	// in its list. shaders\prepared.txt has the sum of the list that is done.
	void Prepare() {
		std::vector<uint8_t> bytes;
		SceUID file = sceIoOpen("app0:shaders.list", SCE_O_RDONLY, 0);
		if (file < 0) return;
		SceOff size = sceIoLseek(file, 0, SCE_SEEK_END);
		sceIoLseek(file, 0, SCE_SEEK_SET);
		if (size > 0 && size < 16 << 20) bytes.resize(size_t(size));
		const bool whole = !bytes.empty() && sceIoRead(file, bytes.data(), SceSize(bytes.size())) == int(bytes.size());
		sceIoClose(file);
		shader_list::List list;
		if (!whole || !shader_list::Read(bytes.data(), bytes.size(), list)) { HostLog("the list of shaders cannot be read"); return; }
		std::vector<uint8_t>().swap(bytes);

		std::wstring note = ProgramPath("", "");
		note = note.substr(0, note.find_last_of(L'\\') + 1) + L"prepared.txt";
		char sum[17], had[17] = "";
		snprintf(sum, sizeof sum, "%016llx", (unsigned long long)list.sum);
		DWORD count = 0;
		HANDLE done = CreateFileW(note.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
		if (done != INVALID_HANDLE_VALUE) {
			if (!ReadFile(done, had, 16, &count, nullptr)) count = 0;
			CloseHandle(done);
			if (count == 16 && !memcmp(had, sum, 16)) return;
		}

		std::vector<std::pair<uint32_t, uint32_t>> wanted;
		for (const auto & pair : list.pairs)
			if (GetFileAttributesW(ProgramPath(list.texts[pair.first], list.texts[pair.second]).c_str()) == INVALID_FILE_ATTRIBUTES) wanted.push_back(pair);
		HostLog("shaders: %u of the list's %u are to be compiled", unsigned(wanted.size()), unsigned(list.pairs.size()));
		const double from = HostSeconds();
		if (!wanted.empty()) {
			GLuint picture = 0;
			glGenTextures(1, &picture);
			std::vector<uint32_t> pixels;
			for (uint32_t i = 0; i <= wanted.size(); i++) {
				shader_list::Paint(pixels, i, uint32_t(wanted.size()));
				ShowPicture(picture, pixels);
				sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);   // (nobody presses anything: it would go to sleep)
				if (i == wanted.size()) break;
				GLuint prog = glCreateProgram();
				CompileProgram(prog, list.texts[wanted[i].first], list.texts[wanted[i].second]);
				glDeleteProgram(prog);
			}
			glFinish();
			glDeleteTextures(1, &picture);
			glBindTexture(GL_TEXTURE_2D, 0);
			memset(boundTex, 0, sizeof boundTex);
			boundProgram = ~0u;
			stateKnown = false;
		}
		HostLog("shaders: done in %.0f seconds", HostSeconds() - from);
		done = CreateFileW(note.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
		if (done == INVALID_HANDLE_VALUE) return;
		WriteFile(done, sum, 16, &count, nullptr);
		CloseHandle(done);
	}

	void ShowPicture(GLuint picture, const std::vector<uint32_t> & pixels) {
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, picture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, shader_list::WIDE, shader_list::HIGH, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glViewport(0, 0, 960, 544);
		Scissor(nullptr);
		glDisable(GL_DEPTH_TEST), glDisable(GL_STENCIL_TEST), glDisable(GL_BLEND), glDisable(GL_CULL_FACE);
		glDepthMask(GL_FALSE);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		boundProgram = ~0u;
		memset(boundTex, 0, sizeof boundTex);
		DrawQuad(picture, GL_NEAREST, true);
		vsync_interval = 0;
		vglSwapBuffers(GL_FALSE);
	}

#ifndef PORT_RELEASE
	// JSRF_RECORDSHADERS=1: every pair drawn with is added to shaders.rec, of which vita/shaderlist.py makes the list
	static void Record(const std::string & vs, const std::string & ps) {
		static const bool on = getenv("JSRF_RECORDSHADERS") && atoi(getenv("JSRF_RECORDSHADERS"));
		if (!on) return;
		SceUID file = sceIoOpen("ux0:/data/jet2/shaders.rec", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666);
		if (file < 0) return;
		const uint32_t lengths[2] = { uint32_t(vs.size()), uint32_t(ps.size()) };
		std::string all = "PAIR";
		all.append((const char *)lengths, 8);
		all += vs + ps;
		sceIoWrite(file, all.data(), SceSize(all.size()));
		sceIoClose(file);
	}
#endif

	Linked * LinkFor(Shader * vs, Shader * ps) {
		auto key = std::make_pair(vs->shader, ps->shader);
		auto it = linked.find(key);
		if (it != linked.end()) return it->second;
		GLuint prog = glCreateProgram();
#ifndef PORT_RELEASE
		Record(vs->text, ps->text);
#endif
		if (!LoadProgram(prog, vs->text, ps->text)) CompileProgram(prog, vs->text, ps->text);
		GLint ok = 0;
		glGetProgramiv(prog, GL_LINK_STATUS, &ok);
		if (!ok) {
			char log[4096];
			glGetProgramInfoLog(prog, sizeof log, nullptr, log);
			HostLog("vitaGL: link failed: %s", log);
			glDeleteProgram(prog);
			linked[key] = nullptr;
			return nullptr;
		}
		Linked * l = new Linked;
		l->program = prog;
		for (const hlsl2glsl::Constant & c : vs->constants)
			l->uploads.push_back({ glGetUniformLocation(prog, c.name.c_str()), c.offset, c.slots, c.matrix, false, nullptr });
		for (const hlsl2glsl::Constant & c : ps->constants)
			l->uploads.push_back({ glGetUniformLocation(prog, c.name.c_str()), c.offset, c.slots, c.matrix, true, nullptr });
		for (Linked::Upload & u : l->uploads) u.place = PlaceOf(u.loc, u.slots, u.pixel);
		for (int i = 0; i < 16; i++) {
			char name[8];
			snprintf(name, sizeof name, "attr%d", i);
			l->attr[i] = glGetAttribLocation(prog, name);
		}
		l->vertexId = glGetAttribLocation(prog, "aVertexId");
		glUseProgram(prog);
		auto bindTextures = [&](const Shader * s) {
			for (const hlsl2glsl::Texture & t : s->textures) {
				glUniform1i(glGetUniformLocation(prog, t.name.c_str()), t.stage);
				if (!t.slices.empty()) {   // a 3D texture sampled as a stack: the device says how deep it is
					l->slices[t.stage] = glGetUniformLocation(prog, t.slices.c_str());
					l->texel[t.stage] = glGetUniformLocation(prog, t.texel.c_str());
				}
			}
		};
		bindTextures(vs);
		bindTextures(ps);
		linked[key] = l;
		return l;
	}

	void EnsureRamp(UINT count) {
		// (a pass over the whole picture has no vertices, only indices, and says it has none: it may be the first draw)
		if (ramp && count <= rampCount) return;
		rampCount = std::max(count, 4096u);
		std::vector<float> ids(rampCount);
		for (UINT i = 0; i < rampCount; i++) ids[i] = float(i);
		if (!ramp) glGenBuffers(1, &ramp);
		glBindBuffer(GL_ARRAY_BUFFER, ramp);
		glBufferData(GL_ARRAY_BUFFER, GLsizei(rampCount * 4), ids.data(), GL_STATIC_DRAW);
	}

	// A rectangle of the target, in the game's top-down coordinates, filled with a colour: GL's glClear ignores
	// the scissor, so a partial clear is a quad drawn into a viewport the size of the rectangle.
	void FillRect(Texture * target, const RECT & r, const float rgba[4]) {
		LONG left = std::max(r.left, LONG(0)), top = std::max(r.top, LONG(0));
		LONG right = std::min(r.right, (LONG)target->width), bottom = std::min(r.bottom, (LONG)target->height);
		if (right <= left || bottom <= top) return;
		Scissor(nullptr);   // (the viewport is the rectangle)
		glViewport(GLint(left), GLint(top), GLint(right - left), GLint(bottom - top));
		glUseProgram(solid);
		glUniform4f(solidColour, rgba[0], rgba[1], rgba[2], rgba[3]);
		DrawQuad(0, GL_NEAREST);
	}

	// A full-viewport quad: textured with the blit program when tex is one, plain with the solid program the
	// caller already made current when it is not. Whatever the game's draw had enabled is disabled here.
	// Turned over when it goes to the screen, whose first row is GL's last.
	void DrawQuad(GLuint tex, GLenum filter, bool turned = false) {
		stateKnown = false;
		glDisable(GL_CULL_FACE);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_STENCIL_TEST);
		glDisable(GL_BLEND);
		glDepthMask(GL_FALSE);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glBindBuffer(GL_ARRAY_BUFFER, quadVbo);
		GLint pos = blitPos, uv = -1;
		if (tex) {
			glUseProgram(blit);
			glBindTexture(GL_TEXTURE_2D, tex);
			boundTex[0] = ~0u;
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
			uv = blitUv;
		} else pos = solidPos;
		int want = 0;
		if (pos >= 0) {
			glEnableVertexAttribArray(GLuint(pos));
			glVertexAttribPointer(GLuint(pos), 2, GL_FLOAT, GL_FALSE, 16, (const void *)uintptr_t(0));
			want |= 1 << pos;
		}
		if (uv >= 0) {
			glEnableVertexAttribArray(GLuint(uv));
			glVertexAttribPointer(GLuint(uv), 2, GL_FLOAT, GL_FALSE, 16, (const void *)uintptr_t(8));
			want |= 1 << uv;
		}
		for (int b = 0; b < 16; b++)
			if ((enabled & ~want) & (1 << b)) glDisableVertexAttribArray(GLuint(b));
		enabled = want;
		boundVbo = quadVbo;
		glDrawArrays(GL_TRIANGLE_STRIP, turned ? 4 : 0, 4);
		boundProgram = ~0u;   // the caller's program is not current any more
	}

};

}  // namespace

Device * CreateVulkan(SDL_Window *, UINT, UINT) {
	auto make = []() -> Renderer * {
		static Vita device;
		return &device;
	};
	static const bool one = getenv("JSRF_ONETHREAD") && atoi(getenv("JSRF_ONETHREAD"));
	return one ? make() : OnAThread(make);
}

bool DisplayHdr(SDL_Window *, float * peak) {
	if (peak) *peak = 0.0f;
	return false;
}

}  // namespace gpu

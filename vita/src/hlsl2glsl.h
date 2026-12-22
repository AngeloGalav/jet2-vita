// The HLSL of host/shaders.cpp as GLSL ES 1.00, for vitaGL: the Vita's shaders are made by its driver from GLSL,
// and there is no HLSL compiler here. The dialect the emitter writes is its own and bounded — fixed templates,
// machine generated — so this is a list of the rewrites it needs, not a general compiler: the cbuffer flattened to
// uniforms (with where each member sits in the blob a draw sends), the V2P struct to varyings, the samplers to
// texture2D/textureCube, HLSL's mixing of ints and floats made float, and the few scalar swizzles GLSL forbids.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace hlsl2glsl {

// One member of a cbuffer: where it sits in the blob a draw sends, and how to hand it to GL.
struct Constant {
	std::string name;   // the uniform's name in the translated GLSL
	uint32_t offset;    // bytes from the blob's start
	uint32_t slots;     // the vec4s it occupies: a mat4 is four, a struct array all of its members'
	bool matrix;        // row-major float4x4s: uploaded as they are, with mul swapped to match
};

// One declared texture: what it is, and the uniforms a stacked 3D one's helper reads.
struct Texture {
	std::string name;   // the name the source declared it by: texture0, or t in the host's own helpers
	int stage;          // the register it sits in, so the device can bind the right one
	int kind;           // 2 for 2D, 3 for a 3D one stacked into slices, 6 for a cube
	std::string slices, texel;   // for kind 3: how deep the stack is, and one texel high; empty otherwise
};

struct Program {
	bool ok = false;
	std::string error;
	std::string glsl;
	std::vector<Constant> constants;   // the cbuffer's members, in order
	std::vector<Texture> textures;     // the declared textures, in their order
	uint16_t attributes = 0;           // the ATTRn the vertex shader reads, a float4 each
	bool vertexId = false;             // it reads SV_VertexID instead of any attribute
};

// One shader of host/shaders.cpp's HLSL as GLSL ES 1.00. ok says whether it worked; error says why not.
Program Translate(const std::string & source, bool vertex);

}  // namespace hlsl2glsl

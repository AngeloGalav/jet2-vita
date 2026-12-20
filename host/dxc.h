// Microsoft's DirectX Shader Compiler, on every system: the shaders device.cpp writes in HLSL, compiled to SPIR-V for
// the renderer (gpu_vulkan.cpp draws with it, gpu_metal.mm makes Metal's language of it).
#pragma once
#include <stdint.h>
#include <string>
#include <vector>
#include "gpu.h"

namespace dxc {

bool Load();   // the compiler's library, beside the program; false without it, and the log says so
// With gpu.h's registers bound so: b0 and b1 are 0 and 1, t0-t3 2-5, s0-s3 6-9. flip: a vertex shader's y the other way
// up, as Vulkan's clip space has it of D3D's. Empty when it fails, which is logged with the source (HostShaderFailed).
std::vector<uint32_t> Spirv(gpu::Stage stage, const std::string & source, bool flip);

}

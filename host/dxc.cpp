// The DirectX Shader Compiler (dxc.h), by its library's own interface: Windows' <dxcapi.h>, or posix/dxcapi.h.
#include <windows.h>
#ifdef _WIN32
#include <objbase.h>
#endif
#include <dxcapi.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "dxc.h"
#include "host.h"
#include "native.h"

namespace dxc {

static DxcCreateInstanceProc s_create;

bool Load() {
#if defined(_WIN32)
	const std::string path = HostProgramFolder() + "dxcompiler.dll";
#elif defined(__APPLE__)
	const std::string path = HostProgramFolder() + "libdxcompiler.dylib";   // (in Jet2.app, of a release)
#elif defined(__ANDROID__)
	const std::string path = "libdxcompiler.so";   // (in the app's package, where the system looks)
#else
	const std::string path = HostProgramFolder() + "libdxcompiler.so";
#endif
	SDL_SharedObject * library = SDL_LoadObject(path.c_str());
	if (library) s_create = (DxcCreateInstanceProc)SDL_LoadFunction(library, "DxcCreateInstance");
	if (!s_create) HostLog("shaders: no compiler, which goes beside the program: %s", SDL_GetError());
	return s_create != nullptr;
}

std::vector<uint32_t> Spirv(gpu::Stage stage, const std::string & source, bool flip) {
	thread_local IDxcCompiler3 * compiler;
	if (!compiler && FAILED(s_create(CLSID_DxcCompiler, __uuidof(IDxcCompiler3), (void **)&compiler))) return {};
	std::vector<LPCWSTR> args = { L"-E", L"main", L"-T", stage == gpu::STAGE_VERTEX ? L"vs_6_0" : L"ps_6_0", L"-spirv",
	                              L"-fvk-t-shift", L"2", L"0", L"-fvk-s-shift", L"6", L"0", L"-fvk-use-dx-layout",
	                              L"-fspv-target-env=vulkan1.1" };
	if (stage == gpu::STAGE_PIXEL) args.push_back(L"-fvk-use-dx-position-w");
	else if (flip) args.push_back(L"-fvk-invert-y");
	DxcBuffer buffer = { source.data(), source.size(), DXC_CP_UTF8 };
	IDxcResult * result = nullptr;
	if (FAILED(compiler->Compile(&buffer, args.data(), (UINT32)args.size(), nullptr, __uuidof(IDxcResult), (void **)&result))) return {};
	HRESULT status = E_FAIL;
	result->GetStatus(&status);
	IDxcBlob * object = nullptr;
	if (SUCCEEDED(status)) result->GetOutput(DXC_OUT_OBJECT, __uuidof(IDxcBlob), (void **)&object, nullptr);
	std::vector<uint32_t> words;
	if (!object || !object->GetBufferSize()) {
		IDxcBlobUtf8 * errors = nullptr;
		result->GetOutput(DXC_OUT_ERRORS, __uuidof(IDxcBlobUtf8), (void **)&errors, nullptr);
		HostShaderFailed(source, errors ? errors->GetStringPointer() : "");
		if (errors) errors->Release();
	} else {
		words.resize(object->GetBufferSize() / 4);
		memcpy(words.data(), object->GetBufferPointer(), words.size() * 4);
	}
	if (object) object->Release();
	result->Release();
	return words;
}

}

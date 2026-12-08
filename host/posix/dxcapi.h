// <dxcapi.h> for the systems that are not Windows: the part of the DirectX Shader Compiler's interface that the host
// uses (gpu_vulkan.cpp), as the compiler's library has it there (libdxcompiler.so).
//
// The interfaces are COM's as on Windows, a table of functions that begins with IUnknown's three, and each is named
// by the same identifier; the functions are called as the system calls any C++ member. The library's own header
// declares them over Windows' types at widths of its own (its LONG and ULONG are the system's long, its BOOL a bool),
// which are not windows.h's here, so the declarations are these: the widths below are the library's. A wide string
// is the system's, 32 bits a character, as windows.h's.
#pragma once
#include <windows.h>

struct __declspec(uuid("00000000-0000-0000-C000-000000000046")) IUnknown;
struct __declspec(uuid("8BA5FB08-5195-40e2-AC58-0D989C3A0102")) IDxcBlob;
struct __declspec(uuid("7241d424-2646-4191-97c0-98e96e42fc68")) IDxcBlobEncoding;
struct __declspec(uuid("A3F84EAB-0FAA-497E-A39C-EE6ED60B2D84")) IDxcBlobWide;
struct __declspec(uuid("3DA636C9-BA71-4024-A301-30CBF125305B")) IDxcBlobUtf8;
struct __declspec(uuid("CEDB484A-D4E9-445A-B991-CA21CA157DC2")) IDxcOperationResult;
struct __declspec(uuid("58346CDA-DDE7-4497-9461-6F87AF5E0659")) IDxcResult;
struct __declspec(uuid("228B4687-5A6A-4730-900C-9702B2203F54")) IDxcCompiler3;
struct IDxcIncludeHandler;

struct IUnknown {
	virtual HRESULT QueryInterface(const GUID & iid, void ** object) = 0;
	virtual unsigned long AddRef() = 0;
	virtual unsigned long Release() = 0;
};

// A buffer with its size
struct IDxcBlob : IUnknown {
	virtual void * GetBufferPointer() = 0;
	virtual size_t GetBufferSize() = 0;
};

struct IDxcBlobEncoding : IDxcBlob {
	virtual HRESULT GetEncoding(bool * known, UINT32 * codePage) = 0;
};

// Text as UTF-8, with a zero after it: the compiler's errors
struct IDxcBlobUtf8 : IDxcBlobEncoding {
	virtual const char * GetStringPointer() = 0;
	virtual size_t GetStringLength() = 0;
};

struct IDxcOperationResult : IUnknown {
	virtual HRESULT GetStatus(HRESULT * status) = 0;
	virtual HRESULT GetResult(IDxcBlob ** result) = 0;
	virtual HRESULT GetErrorBuffer(IDxcBlobEncoding ** errors) = 0;
};

// What a result has: the object compiled, the errors, and the kinds the host does not ask for
typedef enum DXC_OUT_KIND {
	DXC_OUT_NONE = 0,
	DXC_OUT_OBJECT = 1,
	DXC_OUT_ERRORS = 2,
	DXC_OUT_PDB = 3,
	DXC_OUT_SHADER_HASH = 4,
	DXC_OUT_DISASSEMBLY = 5,
	DXC_OUT_HLSL = 6,
	DXC_OUT_TEXT = 7,
	DXC_OUT_REFLECTION = 8,
	DXC_OUT_ROOT_SIGNATURE = 9,
	DXC_OUT_EXTRA_OUTPUTS = 10,
	DXC_OUT_REMARKS = 11,
	DXC_OUT_TIME_REPORT = 12,
	DXC_OUT_TIME_TRACE = 13,
	DXC_OUT_FORCE_DWORD = 0xFFFFFFFF
} DXC_OUT_KIND;

struct IDxcResult : IDxcOperationResult {
	virtual bool HasOutput(DXC_OUT_KIND kind) = 0;
	virtual HRESULT GetOutput(DXC_OUT_KIND kind, const GUID & iid, void ** object, IDxcBlobWide ** name) = 0;
	virtual UINT32 GetNumOutputs() = 0;
	virtual DXC_OUT_KIND GetOutputByIndex(UINT32 index) = 0;
	virtual DXC_OUT_KIND PrimaryOutput() = 0;
};

// The source of a shader, and how its text is encoded
#define DXC_CP_ACP 0
#define DXC_CP_UTF8 65001
typedef struct DxcBuffer {
	const void * Ptr;
	size_t Size;
	UINT Encoding;
} DxcBuffer;

struct IDxcCompiler3 : IUnknown {
	virtual HRESULT Compile(const DxcBuffer * source, const wchar_t ** arguments, UINT32 count, IDxcIncludeHandler * includes,
	                        const GUID & iid, void ** result) = 0;
	virtual HRESULT Disassemble(const DxcBuffer * object, const GUID & iid, void ** result) = 0;
};

// The library's one entry, DxcCreateInstance: an object of a class, by one of its interfaces
typedef HRESULT (* DxcCreateInstanceProc)(const GUID & clsid, const GUID & iid, void ** object);

static const GUID CLSID_DxcCompiler = { 0x73e22d93, 0xe6ce, 0x47f3, { 0xb5, 0xbf, 0xf0, 0x66, 0x4f, 0x39, 0xc1, 0xb0 } };

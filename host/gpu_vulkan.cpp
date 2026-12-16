// The graphics API on Vulkan 1.3 (gpu.h): dynamic rendering, push descriptors, and the shaders device.cpp writes in
// HLSL compiled to SPIR-V by Microsoft's DirectX Shader Compiler (dxcompiler.dll beside the executable).
// On the systems that are not Windows the window is SDL's (g_window is its SDL_Window), which loads the system's
// Vulkan and makes the surface, and the compiler is libdxcompiler.so beside the executable (posix/dxcapi.h).
//
// One command buffer records a frame; the textures made during it are uploaded by a second one, submitted before it.
// Every image stays in VK_IMAGE_LAYOUT_GENERAL, and a barrier over all memory goes between one target's draws and
// whatever follows them (a copy, a clear, another target's draws): the frame has a few dozen of those at most.
//
// On Windows it has DLAA: NVIDIA's DLSS at the picture's own resolution, through the DLSS SDK's NGX library (linked in)
// and nvngx_dlss.dll beside the executable.
#define VK_NO_PROTOTYPES
#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#include "gpu.h"
#ifdef _WIN32
#include <objbase.h>
#endif
#include <vulkan/vulkan.h>
#ifndef _WIN32
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <dlfcn.h>
#endif
#include <dxcapi.h>
#ifdef _WIN32
#include <nvsdk_ngx_helpers_vk.h>
#endif
#include <algorithm>
#include <atomic>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include "host.h"

#ifndef JET2_VERSION   // build.py's: the VERSION file
#define JET2_VERSION "0"
#endif

extern "C" volatile long g_hostHoldingLow;   // host/crt.cpp: what is allocated while it is set is the host's, not the game's

void HostDecodeBlock(DWORD format, const uint8_t * block, uint32_t out[16]);   // host/textures.cpp
#ifdef __ANDROID__
std::atomic<bool> g_surfaceNew;   // the app came back to the front, with another surface (host/posix/window.cpp)
#endif

namespace gpu {

#ifdef _WIN32
#define VK_SURFACE(X) X(vkCreateWin32SurfaceKHR)
#else
#define VK_SURFACE(X)   // SDL makes the surface
#endif
#define VK_GLOBAL(X) X(vkCreateInstance) X(vkEnumerateInstanceVersion) X(vkEnumerateInstanceExtensionProperties)
#define VK_INSTANCE(X) \
	X(vkDestroySurfaceKHR) X(vkDestroyInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceFeatures) \
	X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkGetPhysicalDeviceMemoryProperties) \
	X(vkGetPhysicalDeviceFormatProperties) X(vkEnumerateDeviceExtensionProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr) \
	VK_SURFACE(X) X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
	X(vkGetPhysicalDeviceSurfaceFormatsKHR) X(vkGetPhysicalDeviceSurfacePresentModesKHR) X(vkGetPhysicalDeviceFeatures2)
#define VK_DEVICE(X) \
	X(vkGetDeviceQueue) X(vkCreateDescriptorPool) X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) \
	X(vkCmdBindDescriptorSets) X(vkDeviceWaitIdle) X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) \
	X(vkAcquireNextImageKHR) X(vkQueuePresentKHR) X(vkQueueSubmit) X(vkCreateCommandPool) X(vkResetCommandPool) \
	X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCreateFence) X(vkWaitForFences) \
	X(vkResetFences) X(vkCreateSemaphore) X(vkDestroySemaphore) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) \
	X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkBindBufferMemory) X(vkCreateImage) \
	X(vkDestroyImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView) X(vkDestroyImageView) \
	X(vkCreateSampler) X(vkCreateShaderModule) X(vkCreateDescriptorSetLayout) X(vkCreatePipelineLayout) \
	X(vkCreateGraphicsPipelines) X(vkCreatePipelineCache) X(vkGetPipelineCacheData) X(vkCmdPipelineBarrier) \
	X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) X(vkCmdCopyImage) X(vkCmdResolveImage) X(vkCmdBlitImage) X(vkCmdClearColorImage) \
	X(vkCmdClearDepthStencilImage) X(vkCmdClearAttachments) X(vkCmdBeginRendering) X(vkCmdEndRendering) \
	X(vkCmdBindPipeline) X(vkCmdSetViewport) X(vkCmdSetScissor) X(vkCmdSetBlendConstants) X(vkCmdSetStencilReference) \
	X(vkCmdBindVertexBuffers) X(vkCmdBindIndexBuffer) X(vkCmdDrawIndexed) X(vkCmdPushDescriptorSetKHR) X(vkCmdCopyBuffer)

#define VK_DECLARE(name) static PFN_##name name;
static PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
static PFN_vkSetHdrMetadataEXT vkSetHdrMetadataEXT;   // VK_EXT_hdr_metadata's, null where the device has none
VK_GLOBAL(VK_DECLARE)
VK_INSTANCE(VK_DECLARE)
VK_DEVICE(VK_DECLARE)

namespace {

const uint32_t FRAMES = 2;
const VkFormat COLOUR_FORMAT = VK_FORMAT_B8G8R8A8_UNORM;
const VkFormat FLOAT_FORMAT = VK_FORMAT_R16G16B16A16_SFLOAT;       // HDR's colour targets
const VkFormat MOTION_FORMAT = VK_FORMAT_R16G16_SFLOAT;
const VkFormat HDR10_FORMAT = VK_FORMAT_A2B10G10R10_UNORM_PACK32;  // and its window's buffers

// ---- memory -------------------------------------------------------------------------------------------------------
// Images are suballocated from blocks of device memory (a driver allows only a few thousand allocations).

struct Block {
	VkDeviceMemory memory;
	VkDeviceSize size;
	uint32_t type;
	std::map<VkDeviceSize, VkDeviceSize> free;   // offset: size
};

struct Allocation {
	Block * block = nullptr;
	VkDeviceSize offset = 0, size = 0;
};

}  // namespace

struct Texture {
	VkImage image = VK_NULL_HANDLE;
	VkImageView view = VK_NULL_HANDLE;        // sampled: 2D, 3D or cube, every level; of a depth buffer, its depth (DLAA)
	VkImageView attachment = VK_NULL_HANDLE;  // drawn to: the first level
	Allocation memory;
	VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
	UINT width = 0, height = 0;
	VkFormat format = VK_FORMAT_UNDEFINED;
	bool depth = false;
	// a multisampled colour target's samples: attachment is their view and image their average (a depth buffer's own
	// image has the samples)
	VkImage msaa = VK_NULL_HANDLE;
	Allocation msaaMemory;
	uint8_t samples = 1;
	bool dirty = false;   // the samples were drawn to since image was last made from them
};

struct Shader {
	VkShaderModule module = VK_NULL_HANDLE;
	uint16_t attributes = 0;
};

// A part of the geometry pool's buffers (see Vulkan::Pool), or a buffer of its own.
struct Span {
	VkBuffer buffer = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;   // of a buffer of its own
	VkDeviceSize offset = 0;
	uint32_t handle = 0;
	uint8_t size = 0;   // the log2 of its bytes; 0: the buffer is its own
};

struct Geometry {
	Span vertices, indices;
	uint32_t indexCount = 0, firstIndex = 0;
	int32_t vertexOffset = 0;
	VkIndexType indexType = VK_INDEX_TYPE_UINT16;
};

namespace {

struct Chunk {   // host-visible memory a frame streams vertices, indices, constants and uploads through
	VkBuffer buffer;
	VkDeviceMemory memory;
	BYTE * mapped;
	VkDeviceSize size, used;
};

struct Frame {
	VkCommandPool pool;
	VkCommandBuffer commands, uploads;
	VkFence fence;
	VkSemaphore acquired;
	bool uploading = false;
	std::vector<Chunk> chunks;
	size_t chunk = 0;
	std::vector<Texture *> released;
	std::vector<Geometry *> releasedGeometry;
	std::vector<VkDescriptorSet> sets;   // without push descriptors: its draws', kept and written again each frame
	size_t setsUsed = 0;
};

struct Slice {
	VkBuffer buffer;
	VkDeviceSize offset;
	BYTE * data;
};

class Vulkan : public Device {
	HMODULE library = nullptr, dxc = nullptr;
	DxcCreateInstanceProc dxcCreate = nullptr;
	VkInstance instance = VK_NULL_HANDLE;
	VkPhysicalDevice physical = VK_NULL_HANDLE;
	VkPhysicalDeviceProperties properties = {};
	VkPhysicalDeviceMemoryProperties memoryProperties = {};
	VkDevice device = VK_NULL_HANDLE;
	VkQueue queue = VK_NULL_HANDLE;
	uint32_t family = 0;
	VkSurfaceKHR surface = VK_NULL_HANDLE;
	VkSwapchainKHR swapchain = VK_NULL_HANDLE;
	std::vector<VkImage> swapImages;
	std::vector<VkSemaphore> rendered;   // a swapchain image's: its frame is drawn
	VkExtent2D swapExtent = {};
	VkFormat swapFormat = COLOUR_FORMAT;
	VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
	uint32_t swapIndex = 0;
	bool needSwapchain = false;   // an acquire or present failed some other way than out of date: the swapchain is made again
	bool acquired = false;   // a swapchain image is taken for this frame (EndFrame), for Present
	bool vsync = false;
	bool wireframe = false, anisotropy = false;
	bool pushes = true;      // VK_KHR_push_descriptor; some phones' drivers have none, and a draw's are in a set (DescriptorSet)
	bool blocks4x4 = true;   // the GPU reads BC textures; many of the phones' do not, and are given them decoded (CreateTexture)
	bool surfaceCapabilities2 = false, fullScreenExclusive = false;
	bool colourSpaces = false;            // the instance has VK_EXT_swapchain_colorspace: HDR10 can be asked for
	bool hdrWanted = false, hdr = false;  // SetHdr: asked for, and what the swapchain is
	float metaPeak = 0, metaAverage = 0;  // SetHdrMetadata's, sent again when the swapchain is made again
	UINT outputWidth = 0, outputHeight = 0;
	bool windowSized = false;   // the surface has no size of its own: the swapchain's is the window's (CreateSwapchain)
	HWND window = nullptr;
	VkFormat depthFormat = VK_FORMAT_D24_UNORM_S8_UINT;

	VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
	VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
	VkPipelineCache pipelineCache = VK_NULL_HANDLE;
	struct PipelineKey {
		Shader * vs, * ps;
		State state;
		uint32_t targets;   // 1 with a depth buffer, 2 with a motion target, the samples from bit 8, the colour's format from bit 16
		bool operator==(const PipelineKey & o) const { return !memcmp(this, &o, sizeof *this); }
	};
	struct PipelineKeyHash {
		size_t operator()(const PipelineKey & k) const {
			uint64_t h = 0, words[(sizeof(PipelineKey) + 7) / 8] = {};
			memcpy(words, &k, sizeof k);
			for (uint64_t w : words) {
				h = (h ^ w) * 0x9E3779B97F4A7C15ull;
				h ^= h >> 29;
			}
			return (size_t)h;
		}
	};
	std::unordered_map<PipelineKey, VkPipeline, PipelineKeyHash> pipelines;
	PipelineKey lastPipelineKey = {};
	VkPipeline lastPipeline = VK_NULL_HANDLE;
	std::unordered_map<std::string, VkSampler> samplers;

	// Geometry kept (CreateGeometry) is in a pool: buffers of 4 MB handed out in blocks of a power of two bytes, 256 at
	// least; what is larger than a megabyte has a buffer of its own. A block let go is free once the frames that may
	// draw from it are done, and is then the next of its size asked for. The draws of a buffer differ by their offsets
	// only, so it stays bound from one to the next.
	struct Pool {
		std::vector<VkBuffer> pages;
		uint32_t used = PAGE;
		std::vector<uint32_t> free[21];   // by the log2 of the size: page << 14 | offset / 256
		static const uint32_t PAGE = 4 << 20;
	} pool;

	// What the command buffer being recorded has, so that a draw sets only what differs from the one before; all is
	// forgotten when the next is begun.
	struct Bound {
		VkDescriptorBufferInfo constants[2];
		VkImageView views[4];
		VkSampler samplers[4];      // bound
		Sampler samplerOf[4];       // the state last looked up for the stage, and what it gave
		VkSampler samplerFor[4];
		bool pushed;        // every binding was given once
		bool dynamic;       // the viewport and the other dynamic states were
		VkViewport viewport;
		VkRect2D scissor;
		float blendFactor[4];
		uint32_t stencilRef;
		VkBuffer vertexBuffer, indexBuffer;
		VkIndexType indexType;
		uint32_t vertexConstantBytes, pixelConstantBytes;   // of the last sent, 0 for none
	} bound = {};
	alignas(16) BYTE lastVertexConstants[4096], lastPixelConstants[1024];
	VkSampler anySampler = VK_NULL_HANDLE;   // for a stage without a texture
	unsigned newPipelines = 0;
	double cacheSaved = 0;
	SRWLOCK memoryLock = SRWLOCK_INIT;
	std::vector<Block *> blocks;
	Texture * blank = nullptr;   // what an empty texture slot reads

	Frame frames[FRAMES];
	uint32_t frameIndex = 0;
	Frame & frame() { return frames[frameIndex]; }

	// the recording
	VkCommandBuffer cb = VK_NULL_HANDLE;
	Texture * renderColour = nullptr, * renderDepth = nullptr, * renderMotion = nullptr;
	bool rendering = false, written = false;   // written: commands since the last barrier wrote memory
	VkPipeline boundPipeline = VK_NULL_HANDLE;

	// DLAA
	bool dlssHere = false;   // an NVIDIA card, nvngx_dlss.dll, and what NGX asks of the device
#ifdef _WIN32
	bool ngxTried = false, ngxReady = false;
	NVSDK_NGX_Parameter * ngxParameters = nullptr;
	NVSDK_NGX_Handle * dlss = nullptr;
	Texture * dlssOutput = nullptr;
	UINT dlssWidth = 0, dlssHeight = 0;
	VkFormat dlssFormat = VK_FORMAT_UNDEFINED;   // of the pictures it is made for
#endif

	// ---- setup ----------------------------------------------------------------------------------------------------

	bool Fail(const char * what, VkResult r = VK_SUCCESS) {
		HostLog("vulkan: %s (%d)", what, (int)r);
		return false;
	}

	bool HasInstanceExtension(const char * name) {
		uint32_t count = 0;
		if (vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr) != VK_SUCCESS) return false;
		std::vector<VkExtensionProperties> list(count);
		if (vkEnumerateInstanceExtensionProperties(nullptr, &count, list.data()) != VK_SUCCESS) return false;
		for (auto & e : list)
			if (!strcmp(e.extensionName, name)) return true;
		return false;
	}

	static std::wstring ProgramFolder() {
		wchar_t path[MAX_PATH];
		GetModuleFileNameW(nullptr, path, MAX_PATH);
		std::wstring folder = path;
		return folder.substr(0, folder.find_last_of(L'\\') + 1);
	}

	bool LoadDxc() {
		std::wstring folder = ProgramFolder();
#ifdef _WIN32
		dxc = LoadLibraryW((folder + L"dxcompiler.dll").c_str());
		if (!dxc) return Fail("dxcompiler.dll is missing beside the executable");
		dxcCreate = (DxcCreateInstanceProc)GetProcAddress(dxc, "DxcCreateInstance");
#else
#ifdef __APPLE__
		const wchar_t * name = L"libdxcompiler.dylib";
#else
		const wchar_t * name = L"libdxcompiler.so";
#endif
		// with its names its own: the library has a compiler's worth of them
#ifdef __ANDROID__
		dxc = dlopen("libdxcompiler.so", RTLD_NOW | RTLD_LOCAL);   // (in the app's package, where the system looks)
		if (!dxc) HostLog("vulkan: %s", dlerror());
#else
		dxc = dlopen(HostNativePath((folder + name).c_str()).c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
		if (!dxc) return Fail("libdxcompiler is missing beside the executable");
		dxcCreate = (DxcCreateInstanceProc)dlsym(dxc, "DxcCreateInstance");
#endif
		return dxcCreate != nullptr;
	}

	bool CreateInstance() {
#ifdef _WIN32
		library = LoadLibraryW(L"vulkan-1.dll");
		if (!library) return Fail("no vulkan-1.dll (the graphics driver has no Vulkan)");
		vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)GetProcAddress(library, "vkGetInstanceProcAddr");
#else
		if (!SDL_Vulkan_LoadLibrary(nullptr)) return Fail("no Vulkan library (the graphics driver has no Vulkan)");
		vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
		if (!vkGetInstanceProcAddr) return Fail("no vkGetInstanceProcAddr");
#endif
#define VK_LOAD_GLOBAL(name) name = (PFN_##name)vkGetInstanceProcAddr(nullptr, #name);
		VK_GLOBAL(VK_LOAD_GLOBAL)
		uint32_t version = 0;
		if (!vkEnumerateInstanceVersion || vkEnumerateInstanceVersion(&version) != VK_SUCCESS || version < VK_API_VERSION_1_3)
			return Fail("Vulkan 1.3 is needed");
		VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO };
		app.pApplicationName = "Jet2";
		app.apiVersion = VK_API_VERSION_1_3;
#ifdef _WIN32
		std::vector<const char *> extensions = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME };
#else
		// those a surface of SDL's window needs: VK_KHR_surface and the one of the system's windows
		Uint32 needed = 0;
		const char * const * names = SDL_Vulkan_GetInstanceExtensions(&needed);
		if (!names) return Fail("SDL names no surface extensions");
		std::vector<const char *> extensions(names, names + needed);
#endif
		surfaceCapabilities2 = HasInstanceExtension(VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);
		if (surfaceCapabilities2) extensions.push_back(VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);
		colourSpaces = HasInstanceExtension(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
		if (colourSpaces) extensions.push_back(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
		VkInstanceCreateInfo info = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
		// MoltenVK (macOS) is a portability driver: the loader lists it only to an instance that asks for those
		if (HasInstanceExtension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
			extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
			info.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
		}
		info.pApplicationInfo = &app;
		info.enabledExtensionCount = (uint32_t)extensions.size();
		info.ppEnabledExtensionNames = extensions.data();
		// JSRF_VKDEBUG=1: the validation layer, where one is installed (the Vulkan SDK's)
		const char * layer = "VK_LAYER_KHRONOS_validation";
		if (getenv("JSRF_VKDEBUG") && atoi(getenv("JSRF_VKDEBUG"))) {
			info.enabledLayerCount = 1;
			info.ppEnabledLayerNames = &layer;
		}
		VkResult r = vkCreateInstance(&info, nullptr, &instance);
		if (r != VK_SUCCESS && info.enabledLayerCount) {
			info.enabledLayerCount = 0;
			r = vkCreateInstance(&info, nullptr, &instance);
		}
		if (r != VK_SUCCESS) return Fail("vkCreateInstance", r);
#define VK_LOAD_INSTANCE(name) name = (PFN_##name)vkGetInstanceProcAddr(instance, #name);
		VK_INSTANCE(VK_LOAD_INSTANCE)
		return true;
	}

	bool HasExtension(VkPhysicalDevice d, const char * name) {
		uint32_t count = 0;
		vkEnumerateDeviceExtensionProperties(d, nullptr, &count, nullptr);
		std::vector<VkExtensionProperties> list(count);
		vkEnumerateDeviceExtensionProperties(d, nullptr, &count, list.data());
		for (auto & e : list)
			if (!strcmp(e.extensionName, name)) return true;
		return false;
	}

#ifndef _WIN32
	bool MakeSurface() {
		if (SDL_Vulkan_CreateSurface((SDL_Window *)window, instance, nullptr, &surface)) return true;
		surface = VK_NULL_HANDLE;
		HostLog("vulkan: %s", SDL_GetError());
		return Fail("SDL_Vulkan_CreateSurface");
	}
#endif

	bool CreateDevice() {
#ifdef _WIN32
		VkWin32SurfaceCreateInfoKHR si = { VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
		si.hinstance = GetModuleHandleW(nullptr);
		si.hwnd = window;
		VkResult r = vkCreateWin32SurfaceKHR(instance, &si, nullptr, &surface);
		if (r != VK_SUCCESS) return Fail("vkCreateWin32SurfaceKHR", r);
#else
		VkResult r = VK_SUCCESS;
		if (!MakeSurface()) return false;
#endif
		uint32_t count = 0;
		vkEnumeratePhysicalDevices(instance, &count, nullptr);
		std::vector<VkPhysicalDevice> devices(count);
		vkEnumeratePhysicalDevices(instance, &count, devices.data());
		int best = -1;
		for (VkPhysicalDevice d : devices) {
			VkPhysicalDeviceProperties p;
			vkGetPhysicalDeviceProperties(d, &p);
			if (p.apiVersion < VK_API_VERSION_1_3 || !HasExtension(d, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
				continue;
			uint32_t families = 0;
			vkGetPhysicalDeviceQueueFamilyProperties(d, &families, nullptr);
			std::vector<VkQueueFamilyProperties> fp(families);
			vkGetPhysicalDeviceQueueFamilyProperties(d, &families, fp.data());
			for (uint32_t f = 0; f < families; f++) {
				VkBool32 present = VK_FALSE;
				vkGetPhysicalDeviceSurfaceSupportKHR(d, f, surface, &present);
				if (!(fp[f].queueFlags & VK_QUEUE_GRAPHICS_BIT) || !present) continue;
				int score = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0;
				if (score > best) best = score, physical = d, family = f;
				break;
			}
		}
		if (!physical) return Fail("no GPU with Vulkan 1.3 and a queue that draws to the window");
		vkGetPhysicalDeviceProperties(physical, &properties);
		vkGetPhysicalDeviceMemoryProperties(physical, &memoryProperties);
#ifdef _WIN32
		fullScreenExclusive = surfaceCapabilities2 && HasExtension(physical, VK_EXT_FULL_SCREEN_EXCLUSIVE_EXTENSION_NAME);
#endif
		VkPhysicalDeviceFeatures available;
		vkGetPhysicalDeviceFeatures(physical, &available);
		VkPhysicalDeviceVulkan12Features available12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
		VkPhysicalDeviceVulkan13Features available13 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &available12 };
		VkPhysicalDeviceFeatures2 query = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &available13 };
		vkGetPhysicalDeviceFeatures2(physical, &query);
		if (!available13.dynamicRendering) return Fail("no dynamic rendering");
		static const bool decoded = getenv("JSRF_NOBC") && atoi(getenv("JSRF_NOBC"));   // (a test of the decoding)
		blocks4x4 = available.textureCompressionBC && !decoded;
		if (!blocks4x4) HostLog("vulkan: BC textures are decoded: %s", decoded ? "JSRF_NOBC" : "the GPU has none");
		VkPhysicalDeviceFeatures features = {};
		features.textureCompressionBC = blocks4x4;
		features.samplerAnisotropy = anisotropy = available.samplerAnisotropy;
		features.fillModeNonSolid = wireframe = available.fillModeNonSolid;
		VkPhysicalDeviceVulkan13Features features13 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
		features13.dynamicRendering = VK_TRUE;
		VkPhysicalDeviceVulkan12Features features12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
		float priority = 1;
		VkDeviceQueueCreateInfo qi = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
		qi.queueFamilyIndex = family;
		qi.queueCount = 1;
		qi.pQueuePriorities = &priority;
		std::vector<const char *> extensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
		static const bool sets = getenv("JSRF_NOPUSH") && atoi(getenv("JSRF_NOPUSH"));   // (a test of the sets)
		pushes = HasExtension(physical, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME) && !sets;
		if (pushes) extensions.push_back(VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME);
		else HostLog("vulkan: descriptor sets, not push descriptors");
#ifdef _WIN32
		if (fullScreenExclusive) extensions.push_back(VK_EXT_FULL_SCREEN_EXCLUSIVE_EXTENSION_NAME);
#endif
		// a portability driver's device must be told the program knows it is one (VK_KHR_portability_subset)
		if (HasExtension(physical, "VK_KHR_portability_subset")) extensions.push_back("VK_KHR_portability_subset");
		bool hdrMetadata = HasExtension(physical, VK_EXT_HDR_METADATA_EXTENSION_NAME);
		if (hdrMetadata) extensions.push_back(VK_EXT_HDR_METADATA_EXTENSION_NAME);
#ifdef _WIN32
		// DLAA's: the device is made with what NGX asks for, whether or not DLAA is on yet (the menu can turn it on)
		if (available.independentBlend && AskNgx(extensions)) {
			dlssHere = true;
			features.independentBlend = VK_TRUE;
			features.shaderStorageImageWriteWithoutFormat = available.shaderStorageImageWriteWithoutFormat;
			features12.bufferDeviceAddress = available12.bufferDeviceAddress;
			features13.pNext = &features12;
		}
#endif
		VkDeviceCreateInfo di = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &features13 };
		di.queueCreateInfoCount = 1;
		di.pQueueCreateInfos = &qi;
		di.enabledExtensionCount = (uint32_t)extensions.size();
		di.ppEnabledExtensionNames = extensions.data();
		di.pEnabledFeatures = &features;
		r = vkCreateDevice(physical, &di, nullptr, &device);
		if (r != VK_SUCCESS) return Fail("vkCreateDevice", r);
#define VK_LOAD_DEVICE(name) name = (PFN_##name)vkGetDeviceProcAddr(device, #name);
		VK_DEVICE(VK_LOAD_DEVICE)
		vkSetHdrMetadataEXT = hdrMetadata ? (PFN_vkSetHdrMetadataEXT)vkGetDeviceProcAddr(device, "vkSetHdrMetadataEXT") : nullptr;
		vkGetDeviceQueue(device, family, 0, &queue);
		VkFormatProperties fp;
		vkGetPhysicalDeviceFormatProperties(physical, VK_FORMAT_D24_UNORM_S8_UINT, &fp);
		if (!(fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) depthFormat = VK_FORMAT_D32_SFLOAT_S8_UINT;
		// the driver's version is the vendor's own packing: NVIDIA's 10.8.8.6 bits, Intel's on Windows 18.14, the
		// others Vulkan's own
		uint32_t v = properties.driverVersion;
		char driver[32];
		if (properties.vendorID == 0x10DE) snprintf(driver, sizeof driver, "%u.%u", v >> 22, (v >> 14) & 0xFF);
		else if (properties.vendorID == 0x8086) snprintf(driver, sizeof driver, "%u.%u", v >> 14, v & 0x3FFF);
		else snprintf(driver, sizeof driver, "%u.%u.%u", VK_API_VERSION_MAJOR(v), VK_API_VERSION_MINOR(v), VK_API_VERSION_PATCH(v));
		HostLog("vulkan: %s, driver %s, Vulkan %u.%u, vendor %04x device %04x", properties.deviceName, driver,
		        VK_API_VERSION_MAJOR(properties.apiVersion), VK_API_VERSION_MINOR(properties.apiVersion), properties.vendorID,
		        properties.deviceID);
		if (fullScreenExclusive) HostLog("vulkan: exclusive fullscreen disabled");
		return true;
	}

#ifdef _WIN32
	static constexpr const char * NGX_PROJECT = "7c1d4e52-3b0a-4f6e-9a57-2e8f0c6b41d3";

	static std::wstring NgxLogs() {
		std::wstring logs = ProgramFolder() + L"logs";
		CreateDirectoryW(logs.c_str(), nullptr);
		return logs;
	}

	// Whether DLSS may be had from the card, and the device's extensions it needs, added to the list.
	bool AskNgx(std::vector<const char *> & extensions) {
		if (properties.vendorID != 0x10DE) return false;
		if (GetFileAttributesW((ProgramFolder() + L"nvngx_dlss.dll").c_str()) == INVALID_FILE_ATTRIBUTES) {
			HostLog("dlaa: nvngx_dlss.dll is missing beside the executable");
			return false;
		}
		std::wstring logs = NgxLogs();
		NVSDK_NGX_FeatureCommonInfo common = {};
		NVSDK_NGX_FeatureDiscoveryInfo info = {};
		info.SDKVersion = NVSDK_NGX_Version_API;
		info.FeatureID = NVSDK_NGX_Feature_SuperSampling;
		info.Identifier.IdentifierType = NVSDK_NGX_Application_Identifier_Type_Project_Id;
		info.Identifier.v.ProjectDesc = { NGX_PROJECT, NVSDK_NGX_ENGINE_TYPE_CUSTOM, JET2_VERSION };
		info.ApplicationDataPath = logs.c_str();
		info.FeatureInfo = &common;
		uint32_t count = 0;
		VkExtensionProperties * needed = nullptr;
		NVSDK_NGX_Result r = NVSDK_NGX_VULKAN_GetFeatureDeviceExtensionRequirements(instance, physical, &info, &count, &needed);
		if (NVSDK_NGX_FAILED(r)) {
			HostLog("dlaa: NGX does not say what it needs (%08x): an NVIDIA RTX card and a current driver are needed", (unsigned)r);
			return false;
		}
		std::vector<const char *> more;
		for (uint32_t i = 0; i < count; i++) {
			const char * name = needed[i].extensionName;
			bool have = !strcmp(name, VK_EXT_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME);   // Vulkan 1.2's own, which it may not be beside
			for (const char * e : extensions) have |= !strcmp(e, name);
			if (have) continue;
			if (!HasExtension(physical, name)) {
				HostLog("dlaa: the driver has no %s", name);
				return false;
			}
			more.push_back(name);
		}
		extensions.insert(extensions.end(), more.begin(), more.end());
		return true;
	}

	bool StartNgx() {
		if (ngxTried) return ngxReady;
		ngxTried = true;
		if (!dlssHere) return false;
		std::wstring logs = NgxLogs();
		// NGX's own memory is not the game's (host/crt.cpp)
		long held = g_hostHoldingLow;
		g_hostHoldingLow = 1;
		NVSDK_NGX_Result r = NVSDK_NGX_VULKAN_Init_with_ProjectID(NGX_PROJECT, NVSDK_NGX_ENGINE_TYPE_CUSTOM, JET2_VERSION, logs.c_str(),
		                                                          instance, physical, device, vkGetInstanceProcAddr, vkGetDeviceProcAddr);
		if (NVSDK_NGX_SUCCEED(r)) r = NVSDK_NGX_VULKAN_GetCapabilityParameters(&ngxParameters);
		g_hostHoldingLow = held;
		if (NVSDK_NGX_FAILED(r) || !ngxParameters) {
			HostLog("dlaa: NGX did not start (%08x): an NVIDIA RTX card and a current driver are needed", (unsigned)r);
			return false;
		}
		int available = 0, driver = 0, reason = 0;
		ngxParameters->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &available);
		ngxParameters->Get(NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &driver);
		ngxParameters->Get(NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult, &reason);
		if (!available) {
			HostLog("dlaa: DLSS is not available on this card (%08x)%s", (unsigned)reason, driver ? ": the driver is too old" : "");
			return false;
		}
		ngxReady = true;
		return true;
	}

	// A texture of ours, not of the game's draws: DLAA's result.
	Texture * CreateOutput(UINT width, UINT height, VkFormat format) {
		Texture * t = new Texture;
		t->width = width;
		t->height = height;
		t->format = format;
		VkImageCreateInfo info = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
		info.imageType = VK_IMAGE_TYPE_2D;
		info.format = format;
		info.extent = { width, height, 1 };
		info.mipLevels = info.arrayLayers = 1;
		info.samples = VK_SAMPLE_COUNT_1_BIT;
		info.tiling = VK_IMAGE_TILING_OPTIMAL;
		info.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
		VkMemoryRequirements needs;
		VkResult r = vkCreateImage(device, &info, nullptr, &t->image);
		if (r == VK_SUCCESS) vkGetImageMemoryRequirements(device, t->image, &needs);
		if (r != VK_SUCCESS || !Allocate(needs, t->memory)) {
			Destroy(t);
			return nullptr;
		}
		vkBindImageMemory(device, t->image, t->memory.block->memory, t->memory.offset);
		VkImageViewCreateInfo vi = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
		vi.image = t->image;
		vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
		vi.format = format;
		vi.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		vkCreateImageView(device, &vi, nullptr, &t->view);
		Layout(t, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
		return t;
	}

	// A texture of one level into another layout, in the frame's commands and outside a target's draws.
	void Layout(Texture * t, VkImageLayout from, VkImageLayout to) {
		VkImageMemoryBarrier b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		b.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
		b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
		b.oldLayout = from;
		b.newLayout = to;
		b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		b.image = t->image;
		b.subresourceRange = { t->aspect, 0, 1, 0, 1 };
		vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
	}

	// What NGX recorded into the commands may have bound anything: the next draw sets everything again.
	void Forget() {
		boundPipeline = VK_NULL_HANDLE;
		memset(&bound, 0, sizeof bound);
	}

	// DLSS for pictures of that size, made again when the size changes.
	bool MakeDlss(UINT width, UINT height, VkFormat format) {
		if (dlss && dlssWidth == width && dlssHeight == height && dlssFormat == format) return true;
		if (dlss || dlssOutput) {
			// what the commands sent so far use of them is done first
			SubmitCommands(VK_NULL_HANDLE, VK_NULL_HANDLE);
			vkDeviceWaitIdle(device);
			Restart(false);
			if (dlss) NVSDK_NGX_VULKAN_ReleaseFeature(dlss);
			if (dlssOutput) Destroy(dlssOutput);
			dlss = nullptr;
			dlssOutput = nullptr;
		}
		Outside();
		// HDR's pictures are floats, with what is brighter than white: the result holds as much
		dlssOutput = CreateOutput(width, height, format == FLOAT_FORMAT ? FLOAT_FORMAT : VK_FORMAT_R8G8B8A8_UNORM);
		if (!dlssOutput) return false;
		// DLAA: the picture comes out at the size it goes in; preset K is DLSS 4's transformer model
		NVSDK_NGX_DLSS_Create_Params create = {};
		create.Feature.InWidth = create.Feature.InTargetWidth = width;
		create.Feature.InHeight = create.Feature.InTargetHeight = height;
		create.Feature.InPerfQualityValue = NVSDK_NGX_PerfQuality_Value_DLAA;
		create.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_MVLowRes | NVSDK_NGX_DLSS_Feature_Flags_DepthInverted;   // (device.cpp ReverseDepth)
		static const char * linear = getenv("JSRF_DLSS_HDR");
		if (format == FLOAT_FORMAT && !(linear && !atoi(linear))) create.InFeatureCreateFlags |= NVSDK_NGX_DLSS_Feature_Flags_IsHDR;
		NVSDK_NGX_Parameter_SetUI(ngxParameters, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_DLAA, NVSDK_NGX_DLSS_Hint_Render_Preset_K);
		long held = g_hostHoldingLow;
		g_hostHoldingLow = 1;
		NVSDK_NGX_Result r = NGX_VULKAN_CREATE_DLSS_EXT1(device, cb, 1, 1, &dlss, ngxParameters, &create);
		g_hostHoldingLow = held;
		Forget();
		written = true;
		if (NVSDK_NGX_FAILED(r)) {
			HostLog("dlaa: DLSS could not be made for %ux%u (%08x)", width, height, (unsigned)r);
			dlss = nullptr;
			return false;
		}
		dlssWidth = width;
		dlssHeight = height;
		dlssFormat = format;
		HostLog("dlaa: DLSS %ux%u", width, height);
		return true;
	}
#endif

	// HDR10's static metadata (SetHdrMetadata) for the swapchain: BT.2020's primaries, the white D65, the darkest 0.0001
	// nits. Nothing is sent while the swapchain is not HDR10, or where the device has no VK_EXT_hdr_metadata.
	void SendHdrMetadata() {
		if (!vkSetHdrMetadataEXT || !hdr || !swapchain || metaPeak <= 0) return;
		VkHdrMetadataEXT data = { VK_STRUCTURE_TYPE_HDR_METADATA_EXT };
		data.displayPrimaryRed = { 0.708f, 0.292f };
		data.displayPrimaryGreen = { 0.170f, 0.797f };
		data.displayPrimaryBlue = { 0.131f, 0.046f };
		data.whitePoint = { 0.3127f, 0.3290f };
		data.maxLuminance = metaPeak;
		data.minLuminance = 0.0001f;
		data.maxContentLightLevel = metaPeak;
		data.maxFrameAverageLightLevel = metaAverage;
		vkSetHdrMetadataEXT(device, 1, &swapchain, &data);
	}

#ifdef __ANDROID__
	// The app's window has another surface each time the app comes to the front again: the old one is gone with what was
	// made for it. (The device's work is done: every caller of CreateSwapchain waits for it.)
	bool RemakeSurface() {
		if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
		swapchain = VK_NULL_HANDLE;
		swapImages.clear();
		if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
		surface = VK_NULL_HANDLE;
		return MakeSurface();
	}
#endif

	bool CreateSwapchain() {
		VkSurfaceCapabilitiesKHR caps;
#ifdef __ANDROID__
		if ((g_surfaceNew.exchange(false) || !surface) && !RemakeSurface()) return false;
#endif
		VkResult r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
#ifdef __ANDROID__
		if (r == VK_ERROR_SURFACE_LOST_KHR && RemakeSurface()) r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
#endif
		if (r != VK_SUCCESS) return Fail("surface capabilities", r);
		if (!(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT)) return Fail("swapchain transfer destination is unavailable");
		VkExtent2D extent = caps.currentExtent;
		windowSized = extent.width == 0xFFFFFFFF;
		if (windowSized) extent = { outputWidth, outputHeight };
#ifndef _WIN32
		// a surface that leaves its size to the swapchain (Wayland's does): the window's, in pixels. Nothing tells when
		// that changes: Present looks at it again each frame.
		int windowWidth = 0, windowHeight = 0;
		if (windowSized && SDL_GetWindowSizeInPixels((SDL_Window *)window, &windowWidth, &windowHeight) && windowWidth > 0 && windowHeight > 0)
			extent = { (uint32_t)windowWidth, (uint32_t)windowHeight };
#endif
		if (!extent.width || !extent.height) {   // minimised
			swapExtent = extent;
			return true;
		}
		uint32_t count = 0;
		vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &count, nullptr);
		std::vector<VkSurfaceFormatKHR> formats(count);
		vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &count, formats.data());
		if (formats.empty()) return Fail("no surface formats");
		VkSurfaceFormatKHR format = formats[0];
		for (auto & f : formats)
			if (f.format == COLOUR_FORMAT && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) format = f;
		// HDR: 10 bits a colour with the PQ curve and BT.2020's colours (HDR10), where the display shows it
		hdr = false;
		if (hdrWanted && colourSpaces)
			for (auto & f : formats)
				if (f.colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT &&
				    (f.format == HDR10_FORMAT || (f.format == VK_FORMAT_A2R10G10B10_UNORM_PACK32 && !hdr))) {
					format = f;
					hdr = true;
					if (f.format == HDR10_FORMAT) break;
				}
		swapFormat = format.format;
		vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &count, nullptr);
		std::vector<VkPresentModeKHR> modes(count);
		vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &count, modes.data());
		// frames leave when they are done, tearing the picture: the game paces them itself; with vsync, at a refresh
		presentMode = VK_PRESENT_MODE_FIFO_KHR;
		if (!vsync) {
			for (auto m : modes) if (m == VK_PRESENT_MODE_MAILBOX_KHR) presentMode = m;
			for (auto m : modes) if (m == VK_PRESENT_MODE_IMMEDIATE_KHR) presentMode = m;
		}
		VkSwapchainCreateInfoKHR info = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
#ifdef _WIN32
		VkSurfaceFullScreenExclusiveInfoEXT fullScreen = { VK_STRUCTURE_TYPE_SURFACE_FULL_SCREEN_EXCLUSIVE_INFO_EXT };
		fullScreen.fullScreenExclusive = VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT;
		if (fullScreenExclusive) info.pNext = &fullScreen;
#endif
		info.surface = surface;
		// three: with two, a frame a little late for the display's refresh waits for the whole next one (30 a second)
		info.minImageCount = std::max(caps.minImageCount, 3u);
		if (caps.maxImageCount) info.minImageCount = std::min(info.minImageCount, caps.maxImageCount);
		info.imageFormat = format.format;
		info.imageColorSpace = format.colorSpace;
		info.imageExtent = extent;
		info.imageArrayLayers = 1;
		info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
		info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
		info.preTransform = caps.currentTransform;
		info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
#ifdef __ANDROID__
		// the screen is a portrait one turned on its side: the system turns the picture (the game draws it upright)
		if (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) info.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
		if (!(caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) info.compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
#endif
		info.presentMode = presentMode;
		info.clipped = VK_TRUE;
		info.oldSwapchain = swapchain;
		VkSwapchainKHR created;
		r = vkCreateSwapchainKHR(device, &info, nullptr, &created);
		if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
		swapchain = VK_NULL_HANDLE;
		for (VkSemaphore s : rendered) vkDestroySemaphore(device, s, nullptr);
		rendered.clear();
		swapImages.clear();
		if (r != VK_SUCCESS) {
			swapExtent = {};
			return Fail("vkCreateSwapchainKHR", r);
		}
		swapchain = created;
		swapExtent = extent;
		SendHdrMetadata();
		vkGetSwapchainImagesKHR(device, swapchain, &count, nullptr);
		swapImages.resize(count);
		vkGetSwapchainImagesKHR(device, swapchain, &count, swapImages.data());
		for (uint32_t i = 0; i < count; i++) {
			VkSemaphoreCreateInfo s = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
			VkSemaphore semaphore;
			vkCreateSemaphore(device, &s, nullptr, &semaphore);
			rendered.push_back(semaphore);
		}
		return true;
	}

	std::wstring PipelineCachePath() {
		wchar_t path[MAX_PATH];
		GetModuleFileNameW(nullptr, path, MAX_PATH);
		std::wstring s = path;
		s = s.substr(0, s.find_last_of(L'\\') + 1) + L"shaders";
		CreateDirectoryW(s.c_str(), nullptr);
		return s + L"\\vulkan_pipelines.bin";
	}

	void SavePipelineCache() {
		size_t size = 0;
		if (vkGetPipelineCacheData(device, pipelineCache, &size, nullptr) != VK_SUCCESS || !size) return;
		std::vector<char> data(size);
		if (vkGetPipelineCacheData(device, pipelineCache, &size, data.data()) != VK_SUCCESS) return;
		if (FILE * f = _wfopen(PipelineCachePath().c_str(), L"wb")) {
			fwrite(data.data(), 1, size, f);
			fclose(f);
		}
	}

	bool CreateObjects() {
		VkDescriptorSetLayoutBinding bindings[10] = {};
		for (uint32_t i = 0; i < 10; i++) {
			bindings[i].binding = i;
			bindings[i].descriptorCount = 1;
			bindings[i].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
			bindings[i].descriptorType = i < 2 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
			                           : i < 6 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLER;
		}
		VkDescriptorSetLayoutCreateInfo li = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
		li.flags = pushes ? VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR : 0;
		li.bindingCount = 10;
		li.pBindings = bindings;
		if (vkCreateDescriptorSetLayout(device, &li, nullptr, &setLayout) != VK_SUCCESS) return Fail("descriptor set layout");
		VkPipelineLayoutCreateInfo pi = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
		pi.setLayoutCount = 1;
		pi.pSetLayouts = &setLayout;
		if (vkCreatePipelineLayout(device, &pi, nullptr, &pipelineLayout) != VK_SUCCESS) return Fail("pipeline layout");
		std::vector<char> cached;
		if (FILE * f = _wfopen(PipelineCachePath().c_str(), L"rb")) {
			fseek(f, 0, SEEK_END);
			cached.resize(ftell(f));
			fseek(f, 0, SEEK_SET);
			cached.resize(fread(cached.data(), 1, cached.size(), f));
			fclose(f);
		}
		VkPipelineCacheCreateInfo ci = { VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO };
		ci.initialDataSize = cached.size();
		ci.pInitialData = cached.data();
		if (vkCreatePipelineCache(device, &ci, nullptr, &pipelineCache) != VK_SUCCESS) {
			ci.initialDataSize = 0;
			vkCreatePipelineCache(device, &ci, nullptr, &pipelineCache);
		}
		for (Frame & f : frames) {
			VkCommandPoolCreateInfo pool = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
			pool.queueFamilyIndex = family;
			vkCreateCommandPool(device, &pool, nullptr, &f.pool);
			VkCommandBufferAllocateInfo ai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
			ai.commandPool = f.pool;
			ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			ai.commandBufferCount = 1;
			vkAllocateCommandBuffers(device, &ai, &f.commands);
			vkAllocateCommandBuffers(device, &ai, &f.uploads);
			VkFenceCreateInfo fi = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
			fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
			vkCreateFence(device, &fi, nullptr, &f.fence);
			VkSemaphoreCreateInfo s = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
			vkCreateSemaphore(device, &s, nullptr, &f.acquired);
		}
		return true;
	}

	// ---- memory -----------------------------------------------------------------------------------------------------

	uint32_t MemoryType(uint32_t bits, VkMemoryPropertyFlags wanted) {
		for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; i++)
			if ((bits & (1u << i)) && (memoryProperties.memoryTypes[i].propertyFlags & wanted) == wanted) return i;
		return UINT32_MAX;
	}

	bool Allocate(const VkMemoryRequirements & needs, Allocation & out) {
		uint32_t type = MemoryType(needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
		if (type == UINT32_MAX) type = MemoryType(needs.memoryTypeBits, 0);
		if (type == UINT32_MAX) return false;
		AcquireSRWLockExclusive(&memoryLock);
		for (Block * b : blocks) {
			if (b->type != type) continue;
			for (auto it = b->free.begin(); it != b->free.end(); ++it) {
				VkDeviceSize start = (it->first + needs.alignment - 1) / needs.alignment * needs.alignment;
				VkDeviceSize end = it->first + it->second;
				if (start + needs.size > end) continue;
				VkDeviceSize first = it->first;
				b->free.erase(it);
				if (start > first) b->free[first] = start - first;
				if (start + needs.size < end) b->free[start + needs.size] = end - (start + needs.size);
				out = { b, start, needs.size };
				ReleaseSRWLockExclusive(&memoryLock);
				return true;
			}
		}
		const VkDeviceSize BLOCK = 32ull << 20;
		Block * b = new Block;
		b->size = std::max(BLOCK, needs.size);
		b->type = type;
		VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
		ai.allocationSize = b->size;
		ai.memoryTypeIndex = type;
		VkResult allocated = vkAllocateMemory(device, &ai, nullptr, &b->memory);
		if (allocated != VK_SUCCESS) {
			delete b;
			VkDeviceSize reserved = 0;
			for (Block * block : blocks) reserved += block->size;
			size_t pooled = blocks.size();
			ReleaseSRWLockExclusive(&memoryLock);
			HostLog("vulkan: out of video memory (request %llu bytes, %zu pooled blocks, %llu bytes reserved, memory type %u, result %d)",
			        (unsigned long long)needs.size, pooled, (unsigned long long)reserved, type, (int)allocated);
			return false;
		}
		blocks.push_back(b);
		if (needs.size < b->size) b->free[needs.size] = b->size - needs.size;
		out = { b, 0, needs.size };
		ReleaseSRWLockExclusive(&memoryLock);
		return true;
	}

	void Free(Allocation & a) {
		if (!a.block) return;
		AcquireSRWLockExclusive(&memoryLock);
		auto & free = a.block->free;
		VkDeviceSize start = a.offset, size = a.size;
		auto next = free.lower_bound(start);
		if (next != free.end() && next->first == start + size) {
			size += next->second;
			next = free.erase(next);
		}
		if (next != free.begin()) {
			auto previous = std::prev(next);
			if (previous->first + previous->second == start) {
				start = previous->first;
				size += previous->second;
				free.erase(previous);
			}
		}
		free[start] = size;
		if (free.size() == 1 && start == 0 && size == a.block->size) {
			Block * empty = a.block;
			blocks.erase(std::find(blocks.begin(), blocks.end(), empty));
			vkFreeMemory(device, empty->memory, nullptr);
			delete empty;
		}
		ReleaseSRWLockExclusive(&memoryLock);
		a.block = nullptr;
	}

	// Room in this frame's host-visible memory.
	Slice Stream(VkDeviceSize bytes, VkDeviceSize alignment) {
		Frame & f = frame();
		for (;;) {
			if (f.chunk < f.chunks.size()) {
				Chunk & c = f.chunks[f.chunk];
				VkDeviceSize start = (c.used + alignment - 1) / alignment * alignment;
				if (start + bytes <= c.size) {
					c.used = start + bytes;
					return { c.buffer, start, c.mapped + start };
				}
				f.chunk++;
				continue;
			}
			Chunk c = {};
			c.size = std::max<VkDeviceSize>(32ull << 20, bytes + alignment);
			VkBufferCreateInfo bi = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
			bi.size = c.size;
			bi.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
			           VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
			if (vkCreateBuffer(device, &bi, nullptr, &c.buffer) != VK_SUCCESS) HostFatal("vulkan: buffer of %llu bytes", (unsigned long long)c.size);
			VkMemoryRequirements needs;
			vkGetBufferMemoryRequirements(device, c.buffer, &needs);
			VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
			ai.allocationSize = needs.size;
			ai.memoryTypeIndex = MemoryType(needs.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
			                                                          VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
			if (ai.memoryTypeIndex == UINT32_MAX)
				ai.memoryTypeIndex = MemoryType(needs.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
			if (vkAllocateMemory(device, &ai, nullptr, &c.memory) != VK_SUCCESS) HostFatal("vulkan: out of memory for buffers (%llu bytes, aligned to %llu, %zu chunks)", (unsigned long long)bytes, (unsigned long long)alignment, f.chunks.size());
			vkBindBufferMemory(device, c.buffer, c.memory, 0);
			vkMapMemory(device, c.memory, 0, VK_WHOLE_SIZE, 0, (void **)&c.mapped);
			f.chunks.push_back(c);
			f.chunk = f.chunks.size() - 1;
		}
	}

	// ---- recording --------------------------------------------------------------------------------------------------

	void Barrier(VkCommandBuffer commands) {
		VkMemoryBarrier b = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
		b.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
		b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
		vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &b, 0, nullptr,
		                     0, nullptr);
	}

	// Outside a target's draws, after what came before is done.
	void Outside() {
		if (rendering) {
			vkCmdEndRendering(cb);
			rendering = false;
		}
		if (written) Barrier(cb);
		written = false;
	}

	void Render(Texture * colour, Texture * depth, Texture * motion = nullptr) {
		if (rendering && renderColour == colour && renderDepth == depth && renderMotion == motion) return;
		Outside();
		VkRenderingAttachmentInfo c[2] = { { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO }, { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO } };
		VkRenderingAttachmentInfo d = { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
		VkRenderingInfo info = { VK_STRUCTURE_TYPE_RENDERING_INFO };
		Texture * size = colour ? colour : depth;
		info.renderArea.extent = { size->width, size->height };
		info.layerCount = 1;
		if (colour) {
			c[0].imageView = colour->attachment;
			if (motion) c[1].imageView = motion->attachment;
			for (auto & a : c) {
				a.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
				a.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
				a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			}
			info.colorAttachmentCount = motion ? 2 : 1;
			info.pColorAttachments = c;
		}
		if (depth) {
			d.imageView = depth->attachment;
			d.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			d.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
			d.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			info.pDepthAttachment = &d;
			info.pStencilAttachment = &d;
		}
		vkCmdBeginRendering(cb, &info);
		rendering = true;
		written = true;
		renderColour = colour;
		renderDepth = depth;
		renderMotion = motion;
		boundPipeline = VK_NULL_HANDLE;
	}

	VkCommandBuffer Uploads() {
		Frame & f = frame();
		if (!f.uploading) {
			VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
			bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
			vkBeginCommandBuffer(f.uploads, &bi);
			f.uploading = true;
		}
		return f.uploads;
	}

	void BeginCommands() {
		VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
		bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		cb = frame().commands;
		vkBeginCommandBuffer(cb, &bi);
		rendering = false;
		written = false;
		boundPipeline = VK_NULL_HANDLE;
		memset(&bound, 0, sizeof bound);
	}

	// Sends what is recorded: the uploads, then the frame's commands. wait: a semaphore for the commands to wait on.
	void SubmitCommands(VkSemaphore wait, VkSemaphore signal) {
		Outside();
		Frame & f = frame();
		VkCommandBuffer list[2];
		uint32_t count = 0;
		if (f.uploading) {
			Barrier(f.uploads);
			vkEndCommandBuffer(f.uploads);
			list[count++] = f.uploads;
			f.uploading = false;
		}
		vkEndCommandBuffer(cb);
		list[count++] = cb;
		VkPipelineStageFlags stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
		VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO };
		si.commandBufferCount = count;
		si.pCommandBuffers = list;
		if (wait) {
			si.waitSemaphoreCount = 1;
			si.pWaitSemaphores = &wait;
			si.pWaitDstStageMask = &stage;
		}
		if (signal) {
			si.signalSemaphoreCount = 1;
			si.pSignalSemaphores = &signal;
		}
		vkResetFences(device, 1, &f.fence);
		VkResult r = vkQueueSubmit(queue, 1, &si, f.fence);
		if (r != VK_SUCCESS) HostFatal("vulkan: vkQueueSubmit failed (%d)", (int)r);
	}

	// Waits for the frame's commands, then starts it again: its memory and what it let go are free.
	void Restart(bool resetStream) {
		Frame & f = frame();
		vkWaitForFences(device, 1, &f.fence, VK_TRUE, UINT64_MAX);
		for (Texture * t : f.released) Destroy(t);
		f.released.clear();
		for (Geometry * g : f.releasedGeometry) {
			FreeBlock(g->vertices);
			FreeBlock(g->indices);
			delete g;
		}
		f.releasedGeometry.clear();
		if (resetStream) {
			for (Chunk & c : f.chunks) c.used = 0;
			f.chunk = 0;
		}
		vkResetCommandPool(device, f.pool, 0);
		f.setsUsed = 0;
		BeginCommands();
	}

	bool CreateGeometryBuffer(VkDeviceSize bytes, VkBuffer & buffer, VkDeviceMemory & memory) {
		VkBufferCreateInfo bi = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
		bi.size = bytes;
		bi.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
		if (vkCreateBuffer(device, &bi, nullptr, &buffer) != VK_SUCCESS) return false;
		VkMemoryRequirements needs;
		vkGetBufferMemoryRequirements(device, buffer, &needs);
		VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
		ai.allocationSize = needs.size;
		ai.memoryTypeIndex = MemoryType(needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
		if (ai.memoryTypeIndex == UINT32_MAX) ai.memoryTypeIndex = MemoryType(needs.memoryTypeBits, 0);
		if (ai.memoryTypeIndex == UINT32_MAX || vkAllocateMemory(device, &ai, nullptr, &memory) != VK_SUCCESS) {
			vkDestroyBuffer(device, buffer, nullptr);
			return false;
		}
		vkBindBufferMemory(device, buffer, memory, 0);
		return true;
	}

	bool AllocateBlock(VkDeviceSize bytes, Span & block) {
		uint32_t size = 8;
		while (size <= 20 && (1u << size) < bytes) size++;
		block = {};
		if (size > 20) {
			if (!CreateGeometryBuffer(bytes, block.buffer, block.memory)) return false;
		} else {
			if (!pool.free[size].empty()) {
				block.handle = pool.free[size].back();
				pool.free[size].pop_back();
			} else {
				if (pool.used + (1u << size) > Pool::PAGE) {
					VkBuffer page;
					VkDeviceMemory memory;
					if (!CreateGeometryBuffer(Pool::PAGE, page, memory)) return false;
					pool.pages.push_back(page);
					pool.used = 0;
				}
				block.handle = (uint32_t)(pool.pages.size() - 1) << 14 | pool.used >> 8;
				pool.used += 1u << size;
			}
			block.size = (uint8_t)size;
			block.buffer = pool.pages[block.handle >> 14];
			block.offset = (VkDeviceSize)(block.handle & 0x3FFF) << 8;
		}
		return true;
	}

	// Data into a block's buffer: copied there by the frame's uploads, before its draws.
	void Upload(VkBuffer buffer, VkDeviceSize offset, const void * data, VkDeviceSize bytes) {
		Slice staged = Stream(bytes, 4);
		memcpy(staged.data, data, bytes);
		VkBufferCopy copy = { staged.offset, offset, bytes };
		vkCmdCopyBuffer(Uploads(), staged.buffer, buffer, 1, &copy);
	}

	void FreeBlock(Span & block) {
		if (block.size) {
			pool.free[block.size].push_back(block.handle);
		} else if (block.buffer) {
			vkDestroyBuffer(device, block.buffer, nullptr);
			vkFreeMemory(device, block.memory, nullptr);
		}
		block = {};
	}

	void Destroy(Texture * t) {
		if (t->view) vkDestroyImageView(device, t->view, nullptr);
		if (t->attachment && t->attachment != t->view) vkDestroyImageView(device, t->attachment, nullptr);
		if (t->image) vkDestroyImage(device, t->image, nullptr);
		if (t->msaa) vkDestroyImage(device, t->msaa, nullptr);
		Free(t->msaaMemory);
		Free(t->memory);
		delete t;
	}

	// The average of a multisampled target's samples, for what reads it.
	void Resolve(Texture * t) {
		if (!t->msaa || !t->dirty) return;
		Outside();
		VkImageResolve region = {};
		region.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
		region.dstSubresource = region.srcSubresource;
		region.extent = { t->width, t->height, 1 };
		vkCmdResolveImage(cb, t->msaa, VK_IMAGE_LAYOUT_GENERAL, t->image, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
		written = true;
		t->dirty = false;
	}

	VkSampler SamplerFor(const Sampler & s) {
		static std::string key;
		key.assign((const char *)&s, sizeof s);
		VkSampler & sampler = samplers[key];
		if (sampler) return sampler;
		static const VkSamplerAddressMode address[] = { VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT,
		                                                VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER };
		VkSamplerCreateInfo info = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
		info.minFilter = s.minLinear || s.anisotropic ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
		info.magFilter = s.magLinear || s.anisotropic ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
		info.mipmapMode = s.mipLinear || s.anisotropic ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
		info.addressModeU = address[s.address[0]];
		info.addressModeV = address[s.address[1]];
		info.addressModeW = address[s.address[2]];
		info.mipLodBias = std::clamp(s.lodBias, -properties.limits.maxSamplerLodBias, properties.limits.maxSamplerLodBias);
		info.anisotropyEnable = s.anisotropic && anisotropy;
		info.maxAnisotropy = std::min((float)std::max<int>(s.maxAnisotropy, 1), properties.limits.maxSamplerAnisotropy);
		info.minLod = 0;
		info.maxLod = s.maxLod;
		// Vulkan's borders are black, clear or white: the nearest
		float luminance = (s.border[0] + s.border[1] + s.border[2]) / 3;
		info.borderColor = s.border[3] < 0.5f ? VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK
		                 : luminance < 0.5f ? VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK : VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
		vkCreateSampler(device, &info, nullptr, &sampler);
		return sampler;
	}

	VkPipeline PipelineFor(const Draw & r) {
		PipelineKey k;
		memset(&k, 0, sizeof k);
		k.vs = r.vertexShader;
		k.ps = r.pixelShader;
		k.state = r.state;
		k.targets = (r.depth != nullptr) | (r.motion != nullptr) << 1 | (uint32_t)r.colour->samples << 8 | (uint32_t)r.colour->format << 16;
		// most draws are of the pipeline of the draw before
		if (lastPipeline && k == lastPipelineKey) return lastPipeline;
		VkPipeline & pipeline = pipelines[k];
		if (pipeline) {
			lastPipelineKey = k;
			lastPipeline = pipeline;
			return pipeline;
		}
		const State & s = r.state;
		VkPipelineShaderStageCreateInfo stages[2] = { { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO },
		                                              { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO } };
		stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
		stages[0].module = r.vertexShader->module;
		stages[0].pName = "main";
		stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
		stages[1].module = r.pixelShader->module;
		stages[1].pName = "main";
		VkVertexInputAttributeDescription attributes[16];
		uint32_t count = 0;
		for (int i = 0; i < 16; i++)
			if (r.vertexShader->attributes & (1 << i)) {
				// DXC assigns locations densely in declaration order; the vertex data uses the same packed order.
				attributes[count] = { count, 0, VK_FORMAT_R32G32B32A32_SFLOAT, count * 16 };
				count++;
			}
		VkVertexInputBindingDescription binding = { 0, count * 16, VK_VERTEX_INPUT_RATE_VERTEX };
		VkPipelineVertexInputStateCreateInfo input = { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
		if (count) {
			input.vertexBindingDescriptionCount = 1;
			input.pVertexBindingDescriptions = &binding;
			input.vertexAttributeDescriptionCount = count;
			input.pVertexAttributeDescriptions = attributes;
		}
		static const VkPrimitiveTopology topologies[] = {
			VK_PRIMITIVE_TOPOLOGY_POINT_LIST, VK_PRIMITIVE_TOPOLOGY_LINE_LIST, VK_PRIMITIVE_TOPOLOGY_LINE_STRIP,
			VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP };
		VkPipelineInputAssemblyStateCreateInfo assembly = { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
		assembly.topology = topologies[s.topology];
		VkPipelineViewportStateCreateInfo viewport = { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
		viewport.viewportCount = 1;
		viewport.scissorCount = 1;
		VkPipelineRasterizationStateCreateInfo raster = { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
		raster.polygonMode = s.wireframe && wireframe ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
		raster.cullMode = s.cull == CULL_FRONT ? VK_CULL_MODE_FRONT_BIT : s.cull == CULL_BACK ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;
		raster.frontFace = VK_FRONT_FACE_CLOCKWISE;
		raster.depthBiasEnable = s.depthBias != 0;
		raster.depthBiasConstantFactor = (float)s.depthBias;
		raster.lineWidth = 1;
		VkPipelineMultisampleStateCreateInfo multisample = { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
		multisample.rasterizationSamples = (VkSampleCountFlagBits)r.colour->samples;
		VkPipelineDepthStencilStateCreateInfo depth = { VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
		depth.depthTestEnable = s.depthEnable;
		depth.depthWriteEnable = s.depthEnable && s.depthWrite;
		depth.depthCompareOp = (VkCompareOp)s.depthFunc;
		depth.stencilTestEnable = s.stencilEnable;
		depth.front.failOp = (VkStencilOp)s.stencilFail;
		depth.front.passOp = (VkStencilOp)s.stencilPass;
		depth.front.depthFailOp = (VkStencilOp)s.stencilDepthFail;
		depth.front.compareOp = (VkCompareOp)s.stencilFunc;
		depth.front.compareMask = s.stencilRead;
		depth.front.writeMask = s.stencilWrite;
		depth.back = depth.front;
		static const VkBlendFactor factors[] = {
			VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
			VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, VK_BLEND_FACTOR_DST_ALPHA,
			VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA, VK_BLEND_FACTOR_DST_COLOR, VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR,
			VK_BLEND_FACTOR_SRC_ALPHA_SATURATE, VK_BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR };
		VkPipelineColorBlendAttachmentState blends[2] = {}, & attachment = blends[0];
		attachment.blendEnable = s.blendEnable;
		attachment.srcColorBlendFactor = factors[s.srcColour];
		attachment.dstColorBlendFactor = factors[s.dstColour];
		attachment.srcAlphaBlendFactor = factors[s.srcAlpha];
		attachment.dstAlphaBlendFactor = factors[s.dstAlpha];
		attachment.colorBlendOp = attachment.alphaBlendOp = (VkBlendOp)s.blendOp;
		attachment.colorWriteMask = s.writeMask;
		// the motion of what is drawn replaces that of what it covers
		blends[1].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT;
		VkPipelineColorBlendStateCreateInfo blend = { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
		blend.attachmentCount = r.motion ? 2 : 1;
		blend.pAttachments = blends;
		VkDynamicState dynamics[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_BLEND_CONSTANTS,
		                              VK_DYNAMIC_STATE_STENCIL_REFERENCE };
		VkPipelineDynamicStateCreateInfo dynamic = { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
		dynamic.dynamicStateCount = 4;
		dynamic.pDynamicStates = dynamics;
		VkFormat colours[2] = { r.colour->format, MOTION_FORMAT };
		VkPipelineRenderingCreateInfo rendering = { VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
		rendering.colorAttachmentCount = r.motion ? 2 : 1;
		rendering.pColorAttachmentFormats = colours;
		if (r.depth) rendering.depthAttachmentFormat = rendering.stencilAttachmentFormat = depthFormat;
		VkGraphicsPipelineCreateInfo info = { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rendering };
		info.stageCount = 2;
		info.pStages = stages;
		info.pVertexInputState = &input;
		info.pInputAssemblyState = &assembly;
		info.pViewportState = &viewport;
		info.pRasterizationState = &raster;
		info.pMultisampleState = &multisample;
		info.pDepthStencilState = &depth;
		info.pColorBlendState = &blend;
		info.pDynamicState = &dynamic;
		info.layout = pipelineLayout;
		double start = HostSeconds();
		VkResult result = vkCreateGraphicsPipelines(device, pipelineCache, 1, &info, nullptr, &pipeline);
		g_spent[SPENT_COMPILE] += HostSeconds() - start;
		if (result != VK_SUCCESS) {
			static int logged;
			if (logged++ < 5) HostLog("vulkan: pipeline failed (%d)", (int)result);
			pipeline = VK_NULL_HANDLE;
		}
		newPipelines++;
		return pipeline;
	}

public:
	bool Init(HWND w, UINT width, UINT height) {
		window = w;
		outputWidth = width;
		outputHeight = height;
		if (!LoadDxc() || !CreateInstance() || !CreateDevice() || !CreateObjects()) return false;
		if (!CreateSwapchain()) return false;
		BeginCommands();
		uint32_t white = 0xFFFFFFFF;
		TextureDesc d;
		SubData sub = { &white, 4, 4 };
		blank = CreateTexture(d, &sub);
		return blank != nullptr;
	}

	const char * Name() override { return "Vulkan"; }

	// A BC texture for a GPU that reads none: every level of it as plain colours.
	Texture * CreateDecoded(const TextureDesc & d, const SubData * initial) {
		TextureDesc plain = d;
		plain.format = FORMAT_BGRA8;
		if (!initial) return CreateTexture(plain, nullptr);
		const DWORD format = d.format == FORMAT_BC1 ? 0x0C : d.format == FORMAT_BC2 ? 0x0E : 0x0F;   // the Xbox's numbers
		const UINT blockBytes = d.format == FORMAT_BC1 ? 8 : 16;
		uint32_t levels = d.generateMips ? 1 : d.levels, count = (d.kind == KIND_CUBE ? 6 : 1) * levels;
		std::vector<std::vector<uint32_t>> pixels(count);
		std::vector<SubData> data(count);
		for (uint32_t i = 0; i < count; i++) {
			UINT w = std::max(d.width >> i % levels, 1u), h = std::max(d.height >> i % levels, 1u);
			UINT z = d.kind == KIND_3D ? std::max(d.depth >> i % levels, 1u) : 1;
			pixels[i].resize((size_t)w * h * z);
			for (UINT k = 0; k < z; k++)
				for (UINT by = 0; by < (h + 3) / 4; by++)
					for (UINT bx = 0; bx < (w + 3) / 4; bx++) {
						uint32_t block[16];
						HostDecodeBlock(format, (const uint8_t *)initial[i].data + (size_t)k * initial[i].slicePitch +
						                        (size_t)by * initial[i].rowPitch + (size_t)bx * blockBytes, block);
						for (UINT p = 0; p < 16; p++)
							if (bx * 4 + p % 4 < w && by * 4 + p / 4 < h)
								pixels[i][((size_t)k * h + by * 4 + p / 4) * w + bx * 4 + p % 4] = block[p];
					}
			data[i] = { pixels[i].data(), w * 4, w * h * 4 };
		}
		return CreateTexture(plain, data.data());
	}

	Texture * CreateTexture(const TextureDesc & d, const SubData * initial) override {
		if (!blocks4x4 && d.format >= FORMAT_BC1 && d.format <= FORMAT_BC3) return CreateDecoded(d, initial);
		static const VkFormat formats[] = { COLOUR_FORMAT, VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC2_UNORM_BLOCK,
		                                    VK_FORMAT_BC3_UNORM_BLOCK, VK_FORMAT_UNDEFINED, MOTION_FORMAT,
		                                    FLOAT_FORMAT, HDR10_FORMAT };
		VkFormat format = d.format == FORMAT_DEPTH ? depthFormat : formats[d.format];
		Texture * t = new Texture;
		t->format = format;
		t->width = d.width;
		t->height = d.height;
		t->depth = d.format == FORMAT_DEPTH;
		t->aspect = t->depth ? VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
		uint32_t levels = d.levels;
		if (d.generateMips) {
			levels = 1;
			while (std::max(d.width, d.height) >> levels) levels++;
		}
		uint32_t layers = d.kind == KIND_CUBE ? 6 : 1;
		VkImageCreateInfo info = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
		info.flags = d.kind == KIND_CUBE ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
		info.imageType = d.kind == KIND_3D ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
		info.format = format;
		info.extent = { d.width, d.height, d.kind == KIND_3D ? d.depth : 1 };
		info.mipLevels = levels;
		info.arrayLayers = layers;
		UINT samples = d.target && d.kind == KIND_2D ? std::max(d.samples, 1u) : 1;
		t->samples = (uint8_t)samples;
		info.samples = t->depth ? (VkSampleCountFlagBits)samples : VK_SAMPLE_COUNT_1_BIT;
		info.tiling = VK_IMAGE_TILING_OPTIMAL;
		info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
		bool depthRead = t->depth && dlssHere && samples == 1;   // by DLAA
		if (t->depth) info.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | (depthRead ? VK_IMAGE_USAGE_SAMPLED_BIT : 0);
		else info.usage |= VK_IMAGE_USAGE_SAMPLED_BIT | (d.target ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0);
		info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		VkResult r = vkCreateImage(device, &info, nullptr, &t->image);
		VkMemoryRequirements needs;
		if (r == VK_SUCCESS) vkGetImageMemoryRequirements(device, t->image, &needs);
		if (r != VK_SUCCESS || !Allocate(needs, t->memory)) {
			HostLog("vulkan: texture %ux%u format %d failed (%d)", d.width, d.height, d.format, (int)r);
			if (t->image) vkDestroyImage(device, t->image, nullptr);
			delete t;
			return nullptr;
		}
		vkBindImageMemory(device, t->image, t->memory.block->memory, t->memory.offset);
		VkImageViewCreateInfo vi = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
		vi.image = t->image;
		vi.format = format;
		vi.subresourceRange = { t->aspect, 0, levels, 0, layers };
		if (t->depth) {
			vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
			vkCreateImageView(device, &vi, nullptr, &t->attachment);
			if (depthRead) {
				vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
				vkCreateImageView(device, &vi, nullptr, &t->view);
			}
		} else {
			vi.viewType = d.kind == KIND_3D ? VK_IMAGE_VIEW_TYPE_3D : d.kind == KIND_CUBE ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D;
			vkCreateImageView(device, &vi, nullptr, &t->view);
			if (d.target && samples > 1) {
				VkImageCreateInfo mi = info;
				mi.mipLevels = 1;
				mi.samples = (VkSampleCountFlagBits)samples;
				mi.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
				VkMemoryRequirements more;
				if (vkCreateImage(device, &mi, nullptr, &t->msaa) == VK_SUCCESS) {
					vkGetImageMemoryRequirements(device, t->msaa, &more);
					if (Allocate(more, t->msaaMemory)) {
						vkBindImageMemory(device, t->msaa, t->msaaMemory.block->memory, t->msaaMemory.offset);
					} else {
						vkDestroyImage(device, t->msaa, nullptr);
						t->msaa = VK_NULL_HANDLE;
					}
				}
				if (!t->msaa) t->samples = 1;
			}
			if (d.target) {
				vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
				vi.subresourceRange.levelCount = 1;
				if (t->msaa) vi.image = t->msaa;
				vkCreateImageView(device, &vi, nullptr, &t->attachment);
			}
		}

		// into the general layout, filled from the data (uploads, before the frame's commands)
		VkCommandBuffer up = Uploads();
		VkImageMemoryBarrier b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		b.srcAccessMask = 0;
		b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
		b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		b.image = t->image;
		b.subresourceRange = { t->aspect, 0, levels, 0, layers };
		vkCmdPipelineBarrier(up, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
		if (t->msaa) {
			VkImageMemoryBarrier m = b;
			m.image = t->msaa;
			m.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
			vkCmdPipelineBarrier(up, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &m);
		}
		if (initial) {
			bool compressed = d.format >= FORMAT_BC1 && d.format <= FORMAT_BC3;
			UINT blockBytes = d.format == FORMAT_BC1 ? 8 : 16;
			uint32_t dataLevels = d.generateMips ? 1 : levels;
			std::vector<VkBufferImageCopy> copies;
			for (uint32_t face = 0; face < layers; face++)
				for (uint32_t level = 0; level < dataLevels; level++) {
					const SubData & s = initial[face * dataLevels + level];
					UINT w = std::max(d.width >> level, 1u), h = std::max(d.height >> level, 1u);
					UINT z = d.kind == KIND_3D ? std::max(d.depth >> level, 1u) : 1;
					UINT rowBytes = compressed ? (w + 3) / 4 * blockBytes : w * 4;
					UINT rows = compressed ? (h + 3) / 4 : h;
					Slice slice = Stream((VkDeviceSize)rowBytes * rows * z, 16);
					for (UINT k = 0; k < z; k++)
						for (UINT y = 0; y < rows; y++)
							memcpy(slice.data + ((size_t)k * rows + y) * rowBytes,
							       (const BYTE *)s.data + (size_t)k * s.slicePitch + (size_t)y * s.rowPitch, rowBytes);
					VkBufferImageCopy c = {};
					c.bufferOffset = slice.offset;
					c.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level, face, 1 };
					c.imageExtent = { w, h, z };
					vkCmdCopyBufferToImage(up, slice.buffer, t->image, VK_IMAGE_LAYOUT_GENERAL, 1, &c);
				}
			if (d.generateMips) {
				for (uint32_t level = 1; level < levels; level++) {
					VkImageMemoryBarrier m = b;
					m.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
					m.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
					m.oldLayout = m.newLayout = VK_IMAGE_LAYOUT_GENERAL;
					m.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, level - 1, 1, 0, 1 };
					vkCmdPipelineBarrier(up, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &m);
					VkImageBlit blit = {};
					blit.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level - 1, 0, 1 };
					blit.srcOffsets[1] = { (int32_t)std::max(d.width >> (level - 1), 1u), (int32_t)std::max(d.height >> (level - 1), 1u), 1 };
					blit.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1 };
					blit.dstOffsets[1] = { (int32_t)std::max(d.width >> level, 1u), (int32_t)std::max(d.height >> level, 1u), 1 };
					vkCmdBlitImage(up, t->image, VK_IMAGE_LAYOUT_GENERAL, t->image, VK_IMAGE_LAYOUT_GENERAL, 1, &blit, VK_FILTER_LINEAR);
				}
			}
		}
		return t;
	}

	void Release(Texture * t) override {
		if (t) frame().released.push_back(t);
	}

	void ClearColour(Texture * target, const float rgba[4], const RECT * rects, UINT count) override {
		target->dirty = true;
		if (!rects && !(rendering && renderColour == target)) {
			Outside();
			VkClearColorValue value;
			memcpy(value.float32, rgba, 16);
			VkImageSubresourceRange range = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
			vkCmdClearColorImage(cb, target->msaa ? target->msaa : target->image, VK_IMAGE_LAYOUT_GENERAL, &value, 1, &range);
			written = true;
			return;
		}
		if (!(rendering && renderColour == target)) Render(target, nullptr);
		VkClearAttachment a = { VK_IMAGE_ASPECT_COLOR_BIT, 0 };
		memcpy(a.clearValue.color.float32, rgba, 16);
		std::vector<VkClearRect> list;
		RECT all = { 0, 0, (LONG)target->width, (LONG)target->height };
		for (UINT i = 0; i < (rects ? count : 1); i++) {
			RECT r = rects ? rects[i] : all;
			r.left = std::max(r.left, (LONG)0);
			r.top = std::max(r.top, (LONG)0);
			r.right = std::min(r.right, (LONG)target->width);
			r.bottom = std::min(r.bottom, (LONG)target->height);
			if (r.right <= r.left || r.bottom <= r.top) continue;
			list.push_back({ { { r.left, r.top }, { (uint32_t)(r.right - r.left), (uint32_t)(r.bottom - r.top) } }, 0, 1 });
		}
		if (!list.empty()) vkCmdClearAttachments(cb, 1, &a, (uint32_t)list.size(), list.data());
	}

	void ClearDepth(Texture * target, bool depth, bool stencil, float z, uint8_t s) override {
		VkImageAspectFlags aspect = (depth ? VK_IMAGE_ASPECT_DEPTH_BIT : 0) | (stencil ? VK_IMAGE_ASPECT_STENCIL_BIT : 0);
		if (!aspect) return;
		if (rendering && renderDepth == target) {
			VkClearAttachment a = { aspect, 0 };
			a.clearValue.depthStencil = { z, s };
			VkClearRect r = { { { 0, 0 }, { target->width, target->height } }, 0, 1 };
			vkCmdClearAttachments(cb, 1, &a, 1, &r);
			return;
		}
		Outside();
		VkClearDepthStencilValue value = { z, s };
		VkImageSubresourceRange range = { aspect, 0, 1, 0, 1 };
		vkCmdClearDepthStencilImage(cb, target->image, VK_IMAGE_LAYOUT_GENERAL, &value, 1, &range);
		written = true;
	}

	void Copy(Texture * to, Texture * from) override {
		bool samples = to->msaa && from->msaa && to->samples == from->samples;
		if (!samples) Resolve(from);
		Outside();
		VkImageCopy c = {};
		c.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
		c.dstSubresource = c.srcSubresource;
		c.extent = { std::min(to->width, from->width), std::min(to->height, from->height), 1 };
		if (samples) {
			vkCmdCopyImage(cb, from->msaa, VK_IMAGE_LAYOUT_GENERAL, to->msaa, VK_IMAGE_LAYOUT_GENERAL, 1, &c);
			to->dirty = true;
		} else {
			if (to->msaa) {
				// its samples keep what they had: only what reads it sees the copy, until it is drawn to again
				static bool logged;
				if (!logged) logged = true, HostLog("vulkan: copy of a plain picture into a multisampled target");
			}
			vkCmdCopyImage(cb, from->image, VK_IMAGE_LAYOUT_GENERAL, to->image, VK_IMAGE_LAYOUT_GENERAL, 1, &c);
		}
		written = true;
	}

	UINT Samples(UINT wanted) override {
		VkSampleCountFlags can = properties.limits.framebufferColorSampleCounts & properties.limits.framebufferDepthSampleCounts &
		                         properties.limits.framebufferStencilSampleCounts;
		UINT samples = 1;
		for (UINT n = 2; n <= wanted && n <= 8; n *= 2)
			if (can & n) samples = n;
		return samples;
	}

	bool Read(Texture * texture, std::vector<uint8_t> & pixels, UINT & width, UINT & height) override {
		Resolve(texture);
		Outside();
		width = texture->width;
		height = texture->height;
		UINT bytes = texture->format == FLOAT_FORMAT ? 8 : 4;   // a pixel
		Slice slice = Stream((VkDeviceSize)width * height * bytes, 16);
		VkBufferImageCopy c = {};
		c.bufferOffset = slice.offset;
		c.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
		c.imageExtent = { width, height, 1 };
		vkCmdCopyImageToBuffer(cb, texture->image, VK_IMAGE_LAYOUT_GENERAL, slice.buffer, 1, &c);
		VkMemoryBarrier host = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
		host.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
		vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &host, 0, nullptr, 0, nullptr);
		SubmitCommands(VK_NULL_HANDLE, VK_NULL_HANDLE);
		vkWaitForFences(device, 1, &frame().fence, VK_TRUE, UINT64_MAX);
		if (bytes == 8) FloatToBgra(slice.data, width * 8, width, height, pixels);
		else pixels.assign(slice.data, slice.data + (size_t)width * height * 4);
		Restart(false);
		return true;
	}

	bool ShaderCached(Stage stage, const std::string & source) override {
		return GetFileAttributesW(ShaderCachePath(source, stage == STAGE_VERTEX ? "spirv_vs" : "spirv_ps", 1).c_str()) !=
		       INVALID_FILE_ATTRIBUTES;
	}

	Shader * CreateShader(Stage stage, const std::string & source, uint16_t attributes) override {
		std::wstring cached = ShaderCachePath(source, stage == STAGE_VERTEX ? "spirv_vs" : "spirv_ps", 1);
		std::vector<char> code;
		if (FILE * f = _wfopen(cached.c_str(), L"rb")) {
			fseek(f, 0, SEEK_END);
			code.resize(ftell(f));
			fseek(f, 0, SEEK_SET);
			code.resize(fread(code.data(), 1, code.size(), f));
			fclose(f);
		}
		if (code.empty() || code.size() % 4) {
			code.clear();
			thread_local IDxcCompiler3 * compiler;
			if (!compiler && FAILED(dxcCreate(CLSID_DxcCompiler, __uuidof(IDxcCompiler3), (void **)&compiler))) return nullptr;
			// the bindings of gpu.h's layout: b0 and b1 are 0 and 1, t0-t3 2-5, s0-s3 6-9; y flipped as D3D's clip space
			std::vector<LPCWSTR> args = { L"-E", L"main", L"-T", stage == STAGE_VERTEX ? L"vs_6_0" : L"ps_6_0", L"-spirv",
			                              L"-fvk-t-shift", L"2", L"0", L"-fvk-s-shift", L"6", L"0", L"-fvk-use-dx-layout",
			                              L"-fspv-target-env=vulkan1.1" };
			if (stage == STAGE_VERTEX) args.push_back(L"-fvk-invert-y");
			else args.push_back(L"-fvk-use-dx-position-w");
			DxcBuffer buffer = { source.data(), source.size(), DXC_CP_UTF8 };
			IDxcResult * result = nullptr;
			if (FAILED(compiler->Compile(&buffer, args.data(), (UINT32)args.size(), nullptr, __uuidof(IDxcResult), (void **)&result)))
				return nullptr;
			HRESULT status = E_FAIL;
			result->GetStatus(&status);
			IDxcBlob * object = nullptr;
			if (SUCCEEDED(status)) result->GetOutput(DXC_OUT_OBJECT, __uuidof(IDxcBlob), (void **)&object, nullptr);
			if (!object || !object->GetBufferSize()) {
				IDxcBlobUtf8 * errors = nullptr;
				result->GetOutput(DXC_OUT_ERRORS, __uuidof(IDxcBlobUtf8), (void **)&errors, nullptr);
				HostShaderFailed(source, errors ? errors->GetStringPointer() : "");
				if (errors) errors->Release();
				if (object) object->Release();
				result->Release();
				return nullptr;
			}
			code.assign((const char *)object->GetBufferPointer(), (const char *)object->GetBufferPointer() + object->GetBufferSize());
			object->Release();
			result->Release();
			if (FILE * f = _wfopen(cached.c_str(), L"wb")) {
				fwrite(code.data(), 1, code.size(), f);
				fclose(f);
			}
		}
		VkShaderModuleCreateInfo info = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
		info.codeSize = code.size();
		info.pCode = (const uint32_t *)code.data();
		Shader * shader = new Shader;
		shader->attributes = stage == STAGE_VERTEX ? attributes : 0;
		if (vkCreateShaderModule(device, &info, nullptr, &shader->module) != VK_SUCCESS) {
			delete shader;
			return nullptr;
		}
		return shader;
	}

	Geometry * CreateGeometry(const float * vertices, UINT stride, UINT vertexCount, const uint32_t * indices,
	                          UINT indexCount) override {
		Geometry * g = new Geometry;
		g->indexCount = indexCount;
		bool wide = vertexCount > 0x10000;
		static std::vector<uint16_t> narrow;
		const void * indexData = indices;
		VkDeviceSize indexBytes = (VkDeviceSize)indexCount * 4;
		if (!wide) {
			narrow.resize(indexCount);
			for (UINT i = 0; i < indexCount; i++) narrow[i] = (uint16_t)indices[i];
			indexData = narrow.data();
			indexBytes = (VkDeviceSize)indexCount * 2;
		}
		g->indexType = wide ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16;
		if (!AllocateBlock(indexBytes, g->indices)) {
			delete g;
			return nullptr;
		}
		Upload(g->indices.buffer, g->indices.offset, indexData, indexBytes);
		g->firstIndex = (uint32_t)(g->indices.offset / (wide ? 4 : 2));
		VkDeviceSize vertexBytes = (VkDeviceSize)vertexCount * stride;
		if (vertexBytes) {
			// the vertices at a multiple of their size from the buffer's start, so that its draws name them by number
			if (!AllocateBlock(vertexBytes + stride, g->vertices)) {
				FreeBlock(g->indices);
				delete g;
				return nullptr;
			}
			VkDeviceSize at = (g->vertices.offset + stride - 1) / stride * stride;
			Upload(g->vertices.buffer, at, vertices, vertexBytes);
			g->vertexOffset = (int32_t)(at / stride);
		}
		return g;
	}

	void Release(Geometry * g) override {
		if (g) frame().releasedGeometry.push_back(g);
	}

	// A set of this frame's with everything the draw has bound (b), for a device without push descriptors.
	VkDescriptorSet DescriptorSet(const Bound & b) {
		Frame & f = frame();
		if (f.setsUsed == f.sets.size()) {   // more than any frame before had: another pool, and all of its sets
			const uint32_t SETS = 512;
			VkDescriptorPoolSize sizes[] = { { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, SETS * 2 }, { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, SETS * 4 },
			                                 { VK_DESCRIPTOR_TYPE_SAMPLER, SETS * 4 } };
			VkDescriptorPoolCreateInfo pi = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
			pi.maxSets = SETS;
			pi.poolSizeCount = 3;
			pi.pPoolSizes = sizes;
			VkDescriptorPool pool;
			VkResult r = vkCreateDescriptorPool(device, &pi, nullptr, &pool);
			if (r != VK_SUCCESS) HostFatal("vulkan: descriptor pool (%d)", (int)r);
			std::vector<VkDescriptorSetLayout> layouts(SETS, setLayout);
			VkDescriptorSetAllocateInfo ai = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
			ai.descriptorPool = pool;
			ai.descriptorSetCount = SETS;
			ai.pSetLayouts = layouts.data();
			f.sets.resize(f.sets.size() + SETS);
			r = vkAllocateDescriptorSets(device, &ai, &f.sets[f.setsUsed]);
			if (r != VK_SUCCESS) HostFatal("vulkan: descriptor sets (%d)", (int)r);
		}
		VkDescriptorSet set = f.sets[f.setsUsed++];
		VkWriteDescriptorSet writes[10];
		VkDescriptorImageInfo images[8];
		for (uint32_t i = 0; i < 10; i++) {
			VkWriteDescriptorSet & w = writes[i];
			w = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
			w.dstSet = set;
			w.dstBinding = i;
			w.descriptorCount = 1;
			if (i < 2) {
				w.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
				w.pBufferInfo = &b.constants[i];
				continue;
			}
			w.descriptorType = i < 6 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLER;
			images[i - 2] = i < 6 ? VkDescriptorImageInfo{ VK_NULL_HANDLE, b.views[i - 2], VK_IMAGE_LAYOUT_GENERAL }
			                      : VkDescriptorImageInfo{ b.samplers[i - 6], VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED };
			w.pImageInfo = &images[i - 2];
		}
		vkUpdateDescriptorSets(device, 10, writes, 0, nullptr);
		return set;
	}

	void Submit(const Draw & r) override {
		RECT s = r.scissor;
		s.left = std::max(s.left, (LONG)0);
		s.top = std::max(s.top, (LONG)0);
		s.right = std::min(s.right, (LONG)r.colour->width);
		s.bottom = std::min(s.bottom, (LONG)r.colour->height);
		if (s.right <= s.left || s.bottom <= s.top || (!r.geometry && !r.indexCount)) return;
		VkPipeline pipeline = PipelineFor(r);
		if (!pipeline) return;
		for (Texture * t : r.textures)
			if (t && t->dirty) Resolve(t);
		r.colour->dirty = true;
		Bound & b = bound;
		VkWriteDescriptorSet writes[10];
		VkDescriptorImageInfo images[4], states[4];
		uint32_t writeCount = 0;
		// Each register maps to its own one-element Vulkan binding. Descriptor writes cannot run across bindings.
		auto write = [&](uint32_t binding, VkDescriptorType type) -> VkWriteDescriptorSet & {
			VkWriteDescriptorSet & w = writes[writeCount++];
			w = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
			w.dstBinding = binding;
			w.descriptorCount = 1;
			w.descriptorType = type;
			return w;
		};

		// the constants: those that differ from the last draw's
		VkDeviceSize alignment = properties.limits.minUniformBufferOffsetAlignment;
		bool vertexNew = !b.pushed || r.vertexConstantBytes != b.vertexConstantBytes || r.vertexConstantBytes > sizeof lastVertexConstants ||
		                 memcmp(r.vertexConstants, lastVertexConstants, r.vertexConstantBytes);
		bool pixelNew = !b.pushed || r.pixelConstantBytes != b.pixelConstantBytes || r.pixelConstantBytes > sizeof lastPixelConstants ||
		                memcmp(r.pixelConstants, lastPixelConstants, r.pixelConstantBytes);
		if (vertexNew) {
			Slice vc = Stream(r.vertexConstantBytes, alignment);
			memcpy(vc.data, r.vertexConstants, r.vertexConstantBytes);
			b.constants[0] = { vc.buffer, vc.offset, r.vertexConstantBytes };
			write(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER).pBufferInfo = &b.constants[0];
			b.vertexConstantBytes = r.vertexConstantBytes <= sizeof lastVertexConstants ? r.vertexConstantBytes : 0;
			if (b.vertexConstantBytes) memcpy(lastVertexConstants, r.vertexConstants, r.vertexConstantBytes);
		}
		if (pixelNew) {
			Slice pc = Stream(r.pixelConstantBytes, alignment);
			memcpy(pc.data, r.pixelConstants, r.pixelConstantBytes);
			b.constants[1] = { pc.buffer, pc.offset, r.pixelConstantBytes };
			write(1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER).pBufferInfo = &b.constants[1];
			b.pixelConstantBytes = r.pixelConstantBytes <= sizeof lastPixelConstants ? r.pixelConstantBytes : 0;
			if (b.pixelConstantBytes) memcpy(lastPixelConstants, r.pixelConstants, r.pixelConstantBytes);
		}
		for (uint32_t i = 0; i < 4; i++) {
			VkImageView view = (r.textures[i] ? r.textures[i] : blank)->view;
			if (!b.pushed || view != b.views[i]) {
				b.views[i] = view;
				images[i] = { VK_NULL_HANDLE, view, VK_IMAGE_LAYOUT_GENERAL };
				write(2 + i, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE).pImageInfo = &images[i];
			}
			// a stage without a texture keeps the sampler it has
			VkSampler sampler = b.samplers[i];
			if (r.textures[i]) {
				if (!b.samplerFor[i] || memcmp(&r.samplers[i], &b.samplerOf[i], sizeof(Sampler))) {
					b.samplerOf[i] = r.samplers[i];
					b.samplerFor[i] = SamplerFor(r.samplers[i]);
				}
				sampler = b.samplerFor[i];
			} else if (!sampler) {
				if (!anySampler) {
					Sampler plain;
					memset(&plain, 0, sizeof plain);
					anySampler = SamplerFor(plain);
				}
				sampler = anySampler;
			}
			if (!b.pushed || sampler != b.samplers[i]) {
				b.samplers[i] = sampler;
				states[i] = { sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED };
				write(6 + i, VK_DESCRIPTOR_TYPE_SAMPLER).pImageInfo = &states[i];
			}
		}

		// the vertices and indices: kept, or sent with the draw
		VkBuffer vertexBuffer = VK_NULL_HANDLE, indexBuffer;
		VkIndexType indexType;
		uint32_t indexCount, firstIndex;
		int32_t vertexOffset = 0;
		if (const Geometry * g = r.geometry) {
			vertexBuffer = g->vertices.buffer;
			indexBuffer = g->indices.buffer;
			indexType = g->indexType;
			indexCount = g->indexCount;
			firstIndex = g->firstIndex;
			vertexOffset = g->vertexOffset;
		} else {
			Slice indices = Stream((VkDeviceSize)r.indexCount * 4, 4);
			memcpy(indices.data, r.indices, (size_t)r.indexCount * 4);
			indexBuffer = indices.buffer;
			indexType = VK_INDEX_TYPE_UINT32;
			indexCount = r.indexCount;
			firstIndex = (uint32_t)(indices.offset / 4);
			if (r.vertices && r.stride) {
				// at a multiple of their size, so that they are named by number
				Slice vertices = Stream((VkDeviceSize)r.vertexCount * r.stride, r.stride);
				memcpy(vertices.data, r.vertices, (size_t)r.vertexCount * r.stride);
				vertexBuffer = vertices.buffer;
				vertexOffset = (int32_t)(vertices.offset / r.stride);
			}
		}

		Render(r.colour, r.depth, r.motion);
		if (pipeline != boundPipeline) {
			vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
			boundPipeline = pipeline;
		}
		if (writeCount && !pushes) {
			VkDescriptorSet set = DescriptorSet(b);
			vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &set, 0, nullptr);
		} else if (writeCount) vkCmdPushDescriptorSetKHR(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, writeCount, writes);
		b.pushed = true;
		VkViewport viewport = { r.viewport[0], r.viewport[1], r.viewport[2], r.viewport[3], 0, 1 };
		VkRect2D scissor = { { s.left, s.top }, { (uint32_t)(s.right - s.left), (uint32_t)(s.bottom - s.top) } };
		if (!b.dynamic || memcmp(&viewport, &b.viewport, sizeof viewport)) {
			vkCmdSetViewport(cb, 0, 1, &viewport);
			b.viewport = viewport;
		}
		if (!b.dynamic || memcmp(&scissor, &b.scissor, sizeof scissor)) {
			vkCmdSetScissor(cb, 0, 1, &scissor);
			b.scissor = scissor;
		}
		if (!b.dynamic || memcmp(r.blendFactor, b.blendFactor, sizeof b.blendFactor)) {
			vkCmdSetBlendConstants(cb, r.blendFactor);
			memcpy(b.blendFactor, r.blendFactor, sizeof b.blendFactor);
		}
		if (!b.dynamic || r.stencilRef != b.stencilRef) {
			vkCmdSetStencilReference(cb, VK_STENCIL_FACE_FRONT_AND_BACK, r.stencilRef);
			b.stencilRef = r.stencilRef;
		}
		b.dynamic = true;
		if (vertexBuffer && vertexBuffer != b.vertexBuffer) {
			VkDeviceSize none = 0;
			vkCmdBindVertexBuffers(cb, 0, 1, &vertexBuffer, &none);
			b.vertexBuffer = vertexBuffer;
		}
		if (indexBuffer != b.indexBuffer || indexType != b.indexType) {
			vkCmdBindIndexBuffer(cb, indexBuffer, 0, indexType);
			b.indexBuffer = indexBuffer;
			b.indexType = indexType;
		}
		vkCmdDrawIndexed(cb, indexCount, 1, firstIndex, vertexOffset, 0);
	}

#ifdef _WIN32
	bool CanAntiAlias() override { return StartNgx(); }

	bool AntiAlias(Texture * colour, Texture * depth, Texture * motion, float jitterX, float jitterY, bool reset) override {
		if (!ngxReady || colour->msaa || !depth || !depth->view || !motion || !MakeDlss(colour->width, colour->height, colour->format)) return false;
		Outside();
		Texture * reads[3] = { colour, depth, motion };
		for (Texture * t : reads) Layout(t, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		auto resource = [](Texture * t, VkImageAspectFlags aspect, bool write) {
			return NVSDK_NGX_Create_ImageView_Resource_VK(t->view, t->image, { aspect, 0, 1, 0, 1 }, t->format, t->width, t->height, write);
		};
		NVSDK_NGX_Resource_VK in = resource(colour, VK_IMAGE_ASPECT_COLOR_BIT, false), z = resource(depth, VK_IMAGE_ASPECT_DEPTH_BIT, false),
		                      moved = resource(motion, VK_IMAGE_ASPECT_COLOR_BIT, false), out = resource(dlssOutput, VK_IMAGE_ASPECT_COLOR_BIT, true);
		NVSDK_NGX_VK_DLSS_Eval_Params eval = {};
		eval.Feature.pInColor = &in;
		eval.Feature.pInOutput = &out;
		eval.pInDepth = &z;
		eval.pInMotionVectors = &moved;
		eval.InJitterOffsetX = jitterX;
		eval.InJitterOffsetY = jitterY;
		eval.InRenderSubrectDimensions = { colour->width, colour->height };
		eval.InReset = reset;
		// the motion is in shares of the picture's size
		eval.InMVScaleX = (float)colour->width;
		eval.InMVScaleY = (float)colour->height;
		NVSDK_NGX_Result r = NGX_VULKAN_EVALUATE_DLSS_EXT(cb, dlss, ngxParameters, &eval);
		Forget();
		for (Texture * t : reads) Layout(t, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
		written = true;
		if (NVSDK_NGX_FAILED(r)) {
			static int logged;
			if (logged++ < 5) HostLog("dlaa: DLSS failed (%08x)", (unsigned)r);
			return false;
		}
		// its result over the picture it was made from
		Outside();
		VkImageBlit blit = {};
		blit.srcSubresource = blit.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
		blit.srcOffsets[1] = blit.dstOffsets[1] = { (int32_t)colour->width, (int32_t)colour->height, 1 };
		vkCmdBlitImage(cb, dlssOutput->image, VK_IMAGE_LAYOUT_GENERAL, colour->image, VK_IMAGE_LAYOUT_GENERAL, 1, &blit, VK_FILTER_NEAREST);
		written = true;
		return true;
	}
#endif

	void EndFrame(Texture * back, UINT pictureWidth, UINT pictureHeight) override {
		Resolve(back);
		Outside();
		acquired = false;
#ifdef __ANDROID__
		if (g_surfaceNew) {   // back at the front: the window's new surface, before anything is shown on the old
			SubmitCommands(VK_NULL_HANDLE, VK_NULL_HANDLE);
			vkDeviceWaitIdle(device);
			CreateSwapchain();
			Restart(false);
			Outside();
		}
#endif
		if (swapchain) {
			VkResult r = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, frame().acquired, VK_NULL_HANDLE, &swapIndex);
			if (r == VK_ERROR_OUT_OF_DATE_KHR) {
				SubmitCommands(VK_NULL_HANDLE, VK_NULL_HANDLE);   // what is recorded, before the swapchain goes
				vkDeviceWaitIdle(device);
				CreateSwapchain();
				Restart(false);
				Outside();
				if (swapchain) r = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, frame().acquired, VK_NULL_HANDLE, &swapIndex);
			}
			acquired = swapchain && (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR);
			// (any other failure, the surface lost with the window's state changed away from the game, would otherwise
			// leave the last picture up for good: Present only made the swapchain again when there was none)
			if (swapchain && !acquired) needSwapchain = true;
		}
		if (!acquired) {
			SubmitCommands(VK_NULL_HANDLE, VK_NULL_HANDLE);
			return;
		}
		VkImage image = swapImages[swapIndex];
		VkImageMemoryBarrier b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		b.srcAccessMask = 0;
		b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		b.image = image;
		b.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
		// the picture in the middle of the output size, which the window's buffers are stretched over (as DXGI's scaling)
		float sx = (float)swapExtent.width / outputWidth, sy = (float)swapExtent.height / outputHeight;
		// (a picture larger than it is shown, supersampling, is scaled to its size there)
		UINT width = std::min(pictureWidth, outputWidth), height = std::min(pictureHeight, outputHeight);
		UINT dstX = (outputWidth - width) / 2, dstY = (outputHeight - height) / 2;
		VkImageBlit blit = {};
		blit.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
		blit.srcOffsets[0] = { 0, 0, 0 };
		blit.srcOffsets[1] = { (int32_t)back->width, (int32_t)back->height, 1 };
		blit.dstSubresource = blit.srcSubresource;
		blit.dstOffsets[0] = { (int32_t)(dstX * sx + 0.5f), (int32_t)(dstY * sy + 0.5f), 0 };
		blit.dstOffsets[1] = { (int32_t)((dstX + width) * sx + 0.5f), (int32_t)((dstY + height) * sy + 0.5f), 1 };
		bool whole = blit.dstOffsets[0].x == 0 && blit.dstOffsets[0].y == 0 && blit.dstOffsets[1].x == (int32_t)swapExtent.width &&
		             blit.dstOffsets[1].y == (int32_t)swapExtent.height;
		if (!whole) {
			VkClearColorValue black = { { 0, 0, 0, 1 } };
			vkCmdClearColorImage(cb, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &b.subresourceRange);
			VkMemoryBarrier m = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
			m.srcAccessMask = m.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &m, 0, nullptr, 0, nullptr);
		}
		bool scaled = sx != 1 || sy != 1 || back->width != width || back->height != height;
		vkCmdBlitImage(cb, back->image, VK_IMAGE_LAYOUT_GENERAL, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
		               scaled ? VK_FILTER_LINEAR : VK_FILTER_NEAREST);
		b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		b.dstAccessMask = 0;
		b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
		vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
		SubmitCommands(frame().acquired, rendered[swapIndex]);
	}

	void Present() override {
		if (acquired) {
			VkPresentInfoKHR info = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
			info.waitSemaphoreCount = 1;
			info.pWaitSemaphores = &rendered[swapIndex];
			info.swapchainCount = 1;
			info.pSwapchains = &swapchain;
			info.pImageIndices = &swapIndex;
			VkResult r = vkQueuePresentKHR(queue, &info);
			acquired = false;
#ifdef __ANDROID__
			if (r == VK_SUBOPTIMAL_KHR) r = VK_SUCCESS;   // (said of every frame the system turns, see preTransform)
#endif
			if (r != VK_SUCCESS) {
				vkDeviceWaitIdle(device);
				CreateSwapchain();
			}
		} else if (!swapchain || needSwapchain) {
			needSwapchain = false;
			if (swapchain) vkDeviceWaitIdle(device);
			CreateSwapchain();   // after the window was minimised, or an acquire failed
		}
#ifndef _WIN32
		// the window's size changed under a swapchain that has it (CreateSwapchain)
		int windowWidth = 0, windowHeight = 0;
#ifdef __ANDROID__
		const bool windowSized = true;   // (a foldable opened, a split screen: only suboptimal, which is said always)
#endif
		if (windowSized && swapchain && SDL_GetWindowSizeInPixels((SDL_Window *)window, &windowWidth, &windowHeight) &&
		    windowWidth > 0 && windowHeight > 0 && ((uint32_t)windowWidth != swapExtent.width || (uint32_t)windowHeight != swapExtent.height)) {
			vkDeviceWaitIdle(device);
			CreateSwapchain();
		}
#endif
		// pipelines made this frame kept for the next run, at most every ten seconds
		if (newPipelines && HostSeconds() - cacheSaved > 10) {
			SavePipelineCache();
			newPipelines = 0;
			cacheSaved = HostSeconds();
		}
		frameIndex = (frameIndex + 1) % FRAMES;
		Restart(true);
	}

	void SetVSync(bool on) override {
		if (on == vsync) return;
		vsync = on;
		if (!cb) return;
		SubmitCommands(VK_NULL_HANDLE, VK_NULL_HANDLE);
		vkDeviceWaitIdle(device);
		CreateSwapchain();
		Restart(false);
	}

	void Resize(UINT width, UINT height) override {
		outputWidth = width;
		outputHeight = height;
		SubmitCommands(VK_NULL_HANDLE, VK_NULL_HANDLE);
		vkDeviceWaitIdle(device);
		CreateSwapchain();
		Restart(false);
	}

	void SetHdrMetadata(float maxNits, float maxAverageNits) override {
		metaPeak = maxNits;
		metaAverage = maxAverageNits;
		SendHdrMetadata();
	}

	bool SetHdr(bool on) override {
		bool want = on && colourSpaces && DisplayHdr(window, nullptr);
		if (want != hdrWanted) {
			hdrWanted = want;
			Resize(outputWidth, outputHeight);
		}
		return hdr;
	}
};

}  // namespace

Device * CreateVulkan(HWND window, UINT width, UINT height) {
	Vulkan * v = new Vulkan;
	if (!v->Init(window, width, height)) {
		HostLog("vulkan: not available");
		return nullptr;
	}
	return v;
}

}  // namespace gpu

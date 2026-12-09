#pragma once
#include <windows.h>

struct HostOptions {
	int width = 0, height = 0;  // 0: the desktop's (ReadOptions)
	bool widescreen = true;
	bool fullscreen = true;
	int logic = 240;            // ticks of the game's logic a second: 60 as on the Xbox, 120, 240 or 480 (JSRF/Core/TickRate)
	bool freeLook = true;       // the right stick turns the camera about the player (JSRF/Event/PlayerCameraModes)
	int mouseLook = 1;          // the mouse turns the camera as the right stick does (host/input.cpp; needs freeLook); 0 not
	int mouseSens = 100;        // its sensitivity, percent
	bool cameraRecenter = true; // free look gives the camera back to the game once the player leaves the view alone; off, it stays
	int stickSens = 100;        // how fast the right stick turns the camera, percent of the game's rate
	int stickDead = 20;         // both sticks' dead zone, percent of their travel (host/input.cpp)
	int drawDistance = 22000;   // the far plane, past which nothing is drawn: 5000 as on the Xbox, up to 22000 (HostFarScale)
	int objectDistance = 5000;  //the distance objects are drawn to: 500 as on the Xbox, up to 22000 (HostDrawDistance)
	bool visibilityList = false; // the stage's lists of what can be seen from where decide which of it is drawn
	bool noFog = false;         // no fog
	int anisotropy = 16;        // anisotropic filtering of every smoothed texture: 1 (off, as on the Xbox), 2, 4, 8 or 16
	bool vulkan = false;        // use Vulkan when available; otherwise use D3D11
	bool d3d12 = false;         // use D3D12 when available; otherwise use D3D11 (with no renderer= line: D3D12, or Vulkan under Wine)
	bool dlaa = false;          // anti-aliasing by DLAA (NVIDIA's DLSS at the full resolution) in place of MSAA: D3D12, an RTX card
	int msaa = 4;               // anti-aliasing: the samples of a pixel, 1 (none, as on the Xbox), 2, 4 or 8 (MSAA)
	int renderScale = 100;      // percent of the resolution the picture is drawn at, then scaled to it: 50 to 400 (below 100 it is drawn smaller and scaled up)
	bool vsync = false;         // frames are shown at the display's refresh (no tearing)
	bool hdr = false;           // HDR on a display that shows it (host/device.cpp, HdrPicture): light brighter than white stays so
	int paperWhite = 200;       // with it, how bright the game's white is, in nits: 50 to 500
	int hdrHighlights = 4;      // and the scene's brightest part spread over the range above white (HdrEndScene), up to this many times the white's light: 0 off, 2 to 20. The game's look, not a setting
	int hdrPeak = 0;            // and the brightest the display shows, in nits: 0 what the display says, else 400 to 10000
	int hdrUiWhite = 0;         // how bright the HUD's and the menus' white is, in nits: 0 the same as the game's white, else 80 to 500
	int hdrColour = 0;          // the colours the game's are taken as: 0 BT.709's (as the game was made), 1 DCI-P3's, wider. Not a setting
	int language = -1;          // the game's language: -1 the disc's own, 0 Japanese, 1 English, 2 French, 3 German, 4 Spanish
	// Classic mode (jsrf.ini "classic=1", once "authentic=1"; the launcher's Classic, jsrf_x86.exe): the game as the Xbox ran it, to
	// play it so and to tell what the port changes. The picture is drawn at 640x480 and 4:3, the logic runs at 60 Hz,
	// without freelook, with no picture of the scene smoothed and no frame left out: a frame the GPU is late with slows
	// the game down, as on the Xbox. Fullscreen stays the player's choice (the 640x480 picture scaled to the screen).
	bool authentic = false;
	bool hrtf = false;          // a 3D sound through the Xbox's filters of its direction (host/sound.cpp), which dull it; off: their level and delay alone, none of their colour. On in Classic
	int customMusic = 1;        // the songs in custom/music (host/music.cpp): 0 off, 1 mixed with the game's radio songs, 2 only them. Off in Classic
	char server[160] = "";         // server=: the online world's server (host/online.cpp), address[:port]; none: the game's own
	char serverKey[80] = "";       // serverkey=: the public half of that server's key, to check it is that server
	char name[24] = "";            // name=: this player's name online
};
extern HostOptions g_options;
float HostFarScale();   // the far plane's factor of the original's 5000: the draw distance (host/window.cpp)
extern HWND g_window;
// Whether the window is the one in front, so the keyboard, the mouse and the pads are its; never in the background
// mode (JSRF_BACKGROUND=1, which the tools' test runs set), whose window takes no focus and no input (host/window.cpp)
bool HostWindowFront();
bool HostBackground();
extern volatile bool g_dumpRequested;   // F12: a report of the next frame (see ReportFrameEnd)

void HostPumpMessages();
extern "C" void HostApplyDisplaySettings(int width, int height, bool fullscreen);
extern "C" void HostCycleResolution(int direction);
extern "C" void HostToggleFullscreen();
extern "C" int HostDisplayWidth();
extern "C" int HostDisplayHeight();
extern "C" int HostIsFullscreen();

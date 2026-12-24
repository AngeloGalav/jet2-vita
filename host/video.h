#pragma once
#include <windows.h>

struct SDL_Window;

struct HostOptions {
	int width = 0, height = 0;  // 0: the desktop's (ReadOptions)
	bool widescreen = true;
	bool fullscreen = true;
#ifdef __vita__
	int logic = 60;             // (more is what a fast display is for: four times the work, and the game ran at a fifth of its pace)
#else
	int logic = 240;            // ticks of the game's logic a second: 60 as on the Xbox, 120, 240 or 480 (JSRF/Core/TickRate)
#endif
	bool freeLook = true;       // the right stick turns the camera about the player (JSRF/Event/PlayerCameraModes)
	int mouseLook = 1;          // the mouse turns the camera as the right stick does (host/input.cpp; needs freeLook); 0 not
	int mouseSens = 100;        // its sensitivity, percent
	bool bars = true;           // the black bars over and under an event scene and a talk (jsrf.ini's bars=0: none)
	bool cameraRecenter = true; // free look gives the camera back to the game once the player leaves the view alone; off, it stays
	int stickSens = 100;        // how fast the right stick turns the camera, percent of the game's rate
	int stickDead = 20;         // both sticks' dead zone, percent of their travel (host/input.cpp)
	int drawDistance = 5000;    // the far plane, past which nothing is drawn: 5000 as on the Xbox, up to 10000 (HostFarScale)
	int objectDistance = 500;   // the distance objects are drawn to: 500 as on the Xbox, up to 10000 (HostDrawDistance)
	bool noFog = false;         // no fog
#ifdef __vita__   // (what its graphics chip can bear: the game's own settings and jsrf.ini change them)
	int anisotropy = 1;
	int msaa = 1;
	int renderScale = 100;
#else
	int anisotropy = 16;        // anisotropic filtering of every smoothed texture: 1 (off, as on the Xbox), 2, 4, 8 or 16
	int msaa = 4;               // anti-aliasing: the samples of a pixel, 1 (none, as on the Xbox), 2, 4 or 8 (MSAA)
	int renderScale = 100;      // percent of the resolution the picture is drawn at, then scaled to it: 50 to 400 (below 100 it is drawn smaller and scaled up)
#endif
	int frameRate = 1;          // the Vita's: 0 capped, sixty or an even thirty where sixty cannot be held; 1 thirty; 2 as many as it can
	int textureDetail = 0;      // the Vita's: the largest levels of the world's textures left out, 0 to 2, each a quarter of the memory of the one before
	int pedestrians = 4;        // the Vita's: of every four people in the streets, how many there are (4, 2, 1 or none)
	bool glow = true;           // the Vita's: the red and green cans' glow
	bool vsync = false;         // frames are shown at the display's refresh (no tearing)
	bool hdr = false;           // HDR on a display that shows it (host/device.cpp, HdrPicture): light brighter than white stays so
	int paperWhite = 200;       // with it, how bright the game's white is, in nits: 50 to 500
	int hdrHighlights = 0;      // and the scene's brightest part spread over the range above white (HdrEndScene), up to this many times the white's light: 0 off (nothing is brighter than the game's white), 2 to 20. Not a setting
	int hdrPeak = 0;            // and the brightest the display shows, in nits: 0 what the display says, else 400 to 10000
	int hdrUiWhite = 0;         // how bright the HUD's and the menus' white is, in nits: 0 the same as the game's white, else 80 to 500
	int hdrColour = 0;          // the colours the game's are taken as: 0 BT.709's (as the game was made), 1 DCI-P3's, wider. Not a setting
	int language = -1;          // the game's language: -1 the disc's own, 0 Japanese, 1 English, 2 French, 3 German, 4 Spanish
	// What the sound is made for (host/sound.cpp's Output, jsrf.ini's speakers= by a word): 0 whatever the system's
	// device is, 1 headphones, 2 two speakers, 3 5.1, 4 7.1
	int speakers = 0;
	// The console's own path of a 3D sound in place of that (host/sound.cpp's XboxDsp, jsrf.ini's xboxdsp): 0 off, 1 on
	int xboxDsp = 0;
	// the game's own sound settings, which its save keeps: here once the launcher or the game has set them (-1: the
	// save's), so that the launcher can show and set them (JSRF/Files/SaveData.cpp reads them through HostSoundSetting)
	int musicVolume = -1, effectVolume = -1;   // percent
	int musicShuffle = -1;                     // 0 normal, 1 the chapter's songs shuffled, 2 all of them
	int customMusic = 1;        // the songs in custom/music (host/music.cpp): 0 off, 1 mixed with the game's radio songs, 2 only them
	char server[160] = "";         // server=: the online world's server (host/online.cpp), address[:port]; none: the game's own
	char serverKey[80] = "";       // serverkey=: the public half of that server's key, to check it is that server
	char name[24] = "";            // name=: this player's name online
	bool sync = true;              // sync=0: the story's save is this device's alone, and the server keeps none of it (host/sync.cpp)
};
extern HostOptions g_options;
float HostFarScale();   // the far plane's factor of the original's 5000: the draw distance (host/window.cpp)
extern SDL_Window * g_window;   // the game's (host/sdlwindow.cpp)
// Whether the window is the one in front, so the keyboard, the mouse and the pads are its; never in the background
// mode (JSRF_BACKGROUND=1, which the tools' test runs set), whose window takes no focus and no input (host/window.cpp)
bool HostWindowFront();
bool HostBackground();
extern volatile bool g_dumpRequested;   // F12: a report of the next frame (see ReportFrameEnd)
extern volatile bool g_burstRequested;  // F10: the next frames as a burst (see Burst)

// The window's (host/sdlwindow.cpp), for the game's thread, which made it. A key is Windows' number of it, the mouse's
// buttons among them, and is down only while the window has the keyboard.
void HostPumpMessages();
void HostWindowTitle(const char * text);
void HostErrorBox(const char * text);                // what stops the game, said where the player sees it
bool HostKeyDown(int key);
bool HostKeyName(int key, char * name, int size);    // a key's name as the keyboard's layout has it; false: it has none
bool HostPointerInWindow();                          // the pointer is over the picture
void HostMouseHold(bool hold);                       // the pointer hidden and held in the window, or let go
extern "C" void HostApplyDisplaySettings(int width, int height, bool fullscreen);
extern "C" void HostCycleResolution(int direction);
extern "C" void HostToggleFullscreen();
extern "C" int HostDisplayWidth();
extern "C" int HostDisplayHeight();
extern "C" int HostIsFullscreen();

// The Sound Output setting (host/sound.cpp)
int HostSoundOutputs();
const char * HostSoundOutputWord(int output);
int HostSoundOutputOf(const char * word);
void HostSoundOutputText(char * text, int size);
void HostSoundOutputChanged();

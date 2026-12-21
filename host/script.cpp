// What a test's script reads of the screens that are up, and the buttons it holds: nothing in a game that is played.
#ifdef JET2_TESTS
#include "script.inc"
#else
extern "C" void HostScreen(const char *, ...) {}
const char * HostScriptButton() { return nullptr; }
void HostScriptTick() {}
#endif

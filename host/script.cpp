// JSRF_SCRIPT=file: a test played by what the game shows, not by the clock (tools/flow.py, tools/flows/*.flow).
//
// Every screen that reads the pad says so each tick it does, with what it has under the cursor (HostScreen: the
// title, the save menu, a message box, character select, the pause screen, the garage's menu, the settings, a text
// box, a scene, the music: "music song=N custom=1 started=K", K the songs begun since the start), and the host adds
// the main sequence's step, a talk with a character or that one can be talked to
// ("cantalk talk=1": the right trigger talks), and play ("play ... free" once
// nothing has been in the player's way for half a second). A script is steps, one a line,
// each taken on the first tick it can be:
//
//   wait SCREEN [WORD ...] ["TEXT"] [within SECONDS]   until a screen of that name says every word (cursor=1) and has
//                                                      TEXT somewhere in its line; 30 s of the game's clock unless told.
//                                                      A name that ends in * is every screen that begins so (text:*)
//   press BUTTON                                       one press, and let go, before the next step is looked at
//   hold BUTTON SECONDS                                held that long
//   hold BUTTON until SCREEN [WORD ...] ["TEXT"] [within SECONDS]
//   each SCREEN [WORD ...] press BUTTON until SCREEN [WORD ...] ["TEXT"] [within SECONDS]
//                                                      one press for each time the first screen is up or says
//                                                      something new, until the second is: "each text:* press a"
//                                                      writes out each line of a talk and moves on from it
//   place X Y Z ANGLE                                  the first player put there (a report's "player" line)
//   near talk N DISTANCE | near X Y Z DISTANCE         the first player put that far from the mission's talk character N
//                                                      ("where" numbers them) or from the point, facing it: for a
//                                                      character, in its outer box, where the right trigger talks to it
//   where                                              the first player's place and the talk characters', in the log
//   say TEXT                                           a line of the online world's chat, said as if typed (a command
//                                                      of it: say /who); the lines that are up there are the screens
//                                                      "chat TEXT", one each: wait chat "3 of 64 here"
//                                                      (and "announce TEXT", an admin's that is written large)
//   key NAME                                           a key of the keyboard, for the chat: t enter esc up down
//   wheel NOTCHES                                      the mouse's wheel, up positive
//   shot                                               a screenshot of the next frame (shotNNN.bmp)
//   log TEXT
//   exit                                               the run ends, exit code 0
//
// JSRF_SCRIPT_TRACE=1 logs a line each time other screens are up than the tick before, which is how a flow is written:
// play it as far as it goes and read what came next. A wait that is not met ends the run with exit code 4 and a line that says what was on screen instead. Buttons are
// JSRF_INPUT's: a b x y black white lt rt start back, up down left right (the left stick), dup ddown dleft dright,
// lookleft lookright lookup lookdown, and next (Next song, host/input.cpp). '#' begins a comment.
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <string>
#include <vector>
#include "host.h"

double HostGameSeconds();   // host/device.cpp
bool HostPlaying();         // host/start.cpp
int HostFlowState();
const char * HostStepName(int step);
void HostWhere(int * chapter, int * mission, int * character);
void HostShotNow();         // host/device.cpp
bool HostActionUp(unsigned id);   // host/start.cpp: whether the game has an action of that id
extern "C" int HostPlayerPlace(const float * at, int angleY);   // src/JSRF/Player/CPlayer.cpp
extern "C" int HostPlayerState(float * f, int * i);
extern "C" int HostTalkCharacter(int n, int * index, int * event, float * at);   // src/JSRF/Event/HostGlue.cpp
extern "C" int HostTalkInside(int n, const float * point);
extern "C" int HostTalkOffered(void);
extern "C" void HostNetCancel(void);
extern "C" int HostNetSay(const char * text);   // host/online.cpp
void HostTestKey(int key);                      // host/sdlwindow.cpp
void HostTestWheel(float notches);

namespace {

int KeyOf(const std::string & name) {
	static const struct { const char * name; int key; } keys[] = { { "t", 'T' }, { "enter", VK_RETURN }, { "esc", VK_ESCAPE }, { "up", VK_UP }, { "down", VK_DOWN } };
	for (auto & k : keys)
		if (name == k.name) return k.key;
	return 0;
}

struct Step {
	int line;
	std::string text;                  // the line as written
	std::string verb, button, screen, has;
	std::vector<std::string> words;
	std::string eachScreen;            // of "each": the screen that is pressed at, and its words
	std::vector<std::string> eachWords;
	double seconds = 0, within = 30;
	float at[3] = {};
	int angle = 0, talk = -1;
	float distance = 0;
	bool until = false;
};

bool s_on, s_read;
std::vector<Step> s_steps;
std::vector<std::string> s_now, s_last;   // what the screens said this tick, and in the last whole one
size_t s_step;
int s_phase;              // of a press: 0 not begun, 1 down, 2 let go
double s_since = -1, s_until;
std::string s_down;       // the button held now
std::vector<std::string> s_seen;   // what the screens said during the wait that is on
double s_failed = -1;     // when a wait was not met: the run ends once its shot is taken

const double PRESS = 4.0 / 60, GAP = 4.0 / 60;   // a press is down this long, then up this long, at any update rate

std::vector<std::string> Tokens(const std::string & line) {
	std::vector<std::string> out;
	for (size_t i = 0; i < line.size();) {
		if (line[i] == ' ' || line[i] == '\t') { i++; continue; }
		if (line[i] == '"') {
			size_t end = line.find('"', i + 1);
			if (end == std::string::npos) end = line.size();
			out.push_back("\"" + line.substr(i + 1, end - i - 1));   // (the quote marks it as text)
			i = end + 1;
			continue;
		}
		size_t end = line.find_first_of(" \t", i);
		if (end == std::string::npos) end = line.size();
		out.push_back(line.substr(i, end - i));
		i = end;
	}
	return out;
}

[[noreturn]] void End(int code, const char * why) {
	HostNetCancel();
	HostLogEnded(why);
	fflush(nullptr);
	TerminateProcess(GetCurrentProcess(), code);
	abort();
}

// The screen, words, text and time of a wait, from token i on
void Condition(Step & step, const std::vector<std::string> & t, size_t i) {
	if (i < t.size()) step.screen = t[i++];
	for (; i < t.size(); i++) {
		if (t[i] == "within" && i + 1 < t.size()) step.within = atof(t[++i].c_str());
		else if (t[i][0] == '"') step.has = t[i].substr(1);
		else step.words.push_back(t[i]);
	}
}

void Read() {
	s_read = true;
	const char * path = getenv("JSRF_SCRIPT");
	if (!path) return;
	FILE * file = fopen(path, "r");
	if (!file) {
		HostLog("script: %s is not there", path);
		End(4, "script: no file");
	}
	char buffer[512];
	for (int number = 1; fgets(buffer, sizeof buffer, file); number++) {
		std::string line = buffer;
		line = line.substr(0, line.find('#'));
		while (!line.empty() && strchr(" \t\r\n", line.back())) line.pop_back();
		std::vector<std::string> t = Tokens(line);
		if (t.empty()) continue;
		Step step;
		step.line = number;
		step.text = line.substr(line.find_first_not_of(" \t"));
		step.verb = t[0];
		bool good = true;
		if (step.verb == "wait") Condition(step, t, 1), good = !step.screen.empty();
		else if (step.verb == "press") good = t.size() == 2, step.button = good ? t[1] : "";
		else if (step.verb == "hold") {
			good = t.size() >= 3;
			if (good) step.button = t[1];
			if (good && t[2] == "until") step.until = true, Condition(step, t, 3), good = !step.screen.empty();
			else if (good) step.seconds = atof(t[2].c_str());
		} else if (step.verb == "each") {
			size_t i = 1;
			if (i < t.size()) step.eachScreen = t[i++];
			while (i < t.size() && t[i] != "press") step.eachWords.push_back(t[i++]);
			good = i + 3 < t.size() && t[i + 2] == "until";
			if (good) step.button = t[i + 1], Condition(step, t, i + 3);
		} else if (step.verb == "place") {
			good = t.size() == 5;
			for (int i = 0; good && i < 3; i++) step.at[i] = (float)atof(t[1 + i].c_str());
			if (good) step.angle = atoi(t[4].c_str());
		} else if (step.verb == "near") {
			good = t.size() == 4 && t[1] == "talk" || t.size() == 5;
			if (good && t.size() == 4) step.talk = atoi(t[2].c_str());
			for (int i = 0; good && t.size() == 5 && i < 3; i++) step.at[i] = (float)atof(t[1 + i].c_str());
			if (good) step.distance = (float)atof(t.back().c_str());
		} else if (step.verb == "say") good = step.text.size() > 4;
		else if (step.verb == "key") good = t.size() == 2 && KeyOf(t[1]) != 0, step.button = good ? t[1] : "";
		else if (step.verb == "wheel") good = t.size() == 2, step.distance = good ? (float)atof(t[1].c_str()) : 0;
		else if (step.verb != "where" && step.verb != "shot" && step.verb != "log" && step.verb != "exit") good = false;
		if (!good) {
			HostLog("script: line %d is not a step: %s", number, step.text.c_str());
			End(4, "script: a line that is no step");
		}
		s_steps.push_back(step);
	}
	fclose(file);
	s_on = true;
	HostLog("script: %s, %d steps", path, (int)s_steps.size());
}

bool Met(const std::string & screen, const std::vector<std::string> & wanted, const std::string & has, std::string * by) {
	for (const std::string & said : s_last) {
		std::vector<std::string> words = Tokens(said);
		// (a name that ends in '*' is every screen that begins so: "text:*")
		bool named = !screen.empty() && screen.back() == '*' ? !words.empty() && !words[0].compare(0, screen.size() - 1, screen, 0, screen.size() - 1)
		                                                     : !words.empty() && words[0] == screen;
		if (!named) continue;
		bool all = said.find(has) != std::string::npos;
		for (const std::string & want : wanted) {
			bool found = false;
			for (const std::string & word : words) found |= word == want;
			all &= found;
		}
		if (all) {
			*by = said;
			return true;
		}
	}
	return false;
}

std::string Shown() {
	std::string all;
	for (const std::string & said : s_last) all += (all.empty() ? "" : " | ") + said;
	return all.empty() ? "nothing" : all;
}

// The wait of a step, begun at s_since: met, or the run ends when its time is over
bool Waited(const Step & step, double now) {
	std::string by;
	if (Met(step.screen, step.words, step.has, &by)) {
		HostLog("script %d: %s: at %.2f s, %s", step.line, step.text.c_str(), now, by.c_str());
		return true;
	}
	// what was up meanwhile, each screen's line once, in the order they came
	for (const std::string & said : s_last) {
		bool known = said.compare(0, 5, "step ") == 0;
		for (const std::string & seen : s_seen) known |= seen == said;
		if (!known && s_seen.size() < 24) s_seen.push_back(said);
	}
	if (now - s_since > step.within) {
		HostLog("script %d: %s: NOT MET in %g s. On screen: %s", step.line, step.text.c_str(), step.within, Shown().c_str());
		for (const std::string & seen : s_seen) HostLog("script %d:   while it waited: %s", step.line, seen.c_str());
		HostShotNow();   // what was there instead, as the run's last shot
		s_failed = HostSeconds();
	}
	return false;
}

}

// A screen that reads the pad this tick, by name, and what it has: "save:slots mode=load cursor=0 used=100"
extern "C" void HostScreen(const char * format, ...) {
	if (!s_read) Read();
	if (!s_on) return;
	char line[400];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof line, format, args);
	va_end(args);
	for (char * p = line; *p; p++)
		if ((unsigned char)*p < ' ') *p = ' ';
	s_now.push_back(line);
}

// The button a script holds now, or null (host/input.cpp gives it to the first pad)
const char * HostScriptButton() { return s_on && !s_down.empty() ? s_down.c_str() : nullptr; }

// Once a tick of the game's logic (host/device.cpp)
void HostScriptTick() {
	if (!s_read) Read();
	if (!s_on) return;
	if (s_failed >= 0) {
		if (HostSeconds() - s_failed > 0.5) End(4, "script: a wait was not met");
		return;
	}
	int flow = HostFlowState(), chapter = 0, mission = 0, character = 0;
	HostWhere(&chapter, &mission, &character);
	if (flow >= 0) HostScreen("step %s", HostStepName(flow / 2));
	// a talk with a character, whose text boxes come and go; and play, "free" once the player has had it to themselves
	// for half a second: no talk, text box, scene, message or choice in the way
	static double busy = -1;
	bool talk = HostActionUp(0x1DDE);   // eACTID_TALKEVENT
	if (talk) HostScreen("talk");
	else if (HostPlaying() && HostTalkOffered() >= 0) HostScreen("cantalk talk=%d", HostTalkOffered());   // (the talk mark is over them: the right trigger talks)
	for (const std::string & said : s_now)
		if (said.compare(0, 4, "step") && said.compare(0, 7, "cantalk") && said.compare(0, 5, "chat ") && said.compare(0, 9, "announce ") && said.compare(0, 12, "online:stage") && said.compare(0, 5, "sync ") && said.compare(0, 6, "music ") && said.compare(0, 5, "skin ") && said.compare(0, 5, "model")) busy = HostGameSeconds();
	if (!HostPlaying()) busy = HostGameSeconds();
	else HostScreen("play chapter=%d mission=%d character=%d%s", chapter, mission, character, HostGameSeconds() - busy >= 0.5 ? " free" : "");
	s_last.swap(s_now);
	s_now.clear();
	// JSRF_SCRIPT_TRACE=1 (tools/flow.py --trace): a line each time other screens are up, for whoever writes a flow
	static const bool trace = getenv("JSRF_SCRIPT_TRACE") != nullptr;
	if (trace) {
		static std::string before;
		std::string names;
		for (const std::string & said : s_last) names += said.substr(0, said.find(' ')) + " ";
		if (names != before) HostLog("screens at %.2f s: %s", HostGameSeconds(), Shown().c_str());
		before = names;
	}
	double now = HostGameSeconds();
	// as many steps as can be taken in the tick: a wait already met costs none
	while (s_step < s_steps.size()) {
		const Step & step = s_steps[s_step];
		if (s_since < 0) s_since = now;
		bool done = false;
		if (step.verb == "wait") done = Waited(step, now);
		else if (step.verb == "press" || (step.verb == "hold" && !step.until)) {
			double down = step.verb == "press" ? PRESS : step.seconds;
			if (s_phase == 0) {
				s_phase = 1, s_down = step.button, s_until = now + down;
				HostLog("script %d: %s: at %.2f s", step.line, step.text.c_str(), now);
			} else if (s_phase == 1 && now + 1e-6 >= s_until) s_phase = 2, s_down.clear(), s_until = now + GAP;
			else if (s_phase == 2 && now + 1e-6 >= s_until) done = true;
		} else if (step.verb == "hold") {
			s_down = step.button;
			done = Waited(step, now);
			if (done) s_down.clear();
		} else if (step.verb == "each") {
			// a press for each time the screen is up: the next only once what it said has changed or gone
			static std::string pressedAt;
			std::string by;
			if (s_phase == 1 && now + 1e-6 >= s_until) s_phase = 2, s_down.clear(), s_until = now + GAP;
			else if (s_phase == 2 && now + 1e-6 >= s_until) s_phase = 0;
			if (s_phase == 0) {
				done = Waited(step, now);
				if (done) pressedAt.clear();
				else if (s_failed >= 0) return;
				else if (!Met(step.eachScreen, step.eachWords, "", &by)) pressedAt.clear();
				else if (by != pressedAt) {
					pressedAt = by;
					s_phase = 1, s_down = step.button, s_until = now + PRESS;
					HostLog("script %d: press %s at %.2f s, %s", step.line, step.button.c_str(), now, by.c_str());
				}
			}
		} else if (step.verb == "place") {
			done = HostPlayerPlace(step.at, step.angle) != 0;
			if (done) HostLog("script %d: %s", step.line, step.text.c_str());
			else if (now - s_since > 30) {
				HostLog("script %d: %s: no player to place in 30 s. On screen: %s", step.line, step.text.c_str(), Shown().c_str());
				End(4, "script: no player to place");
			}
		} else if (step.verb == "near") {
			float f[5], to[3] = { step.at[0], step.at[1], step.at[2] };
			int i[5], nth = -1;
			bool there = HostPlayerState(f, i) != 0;
			if (there && step.talk >= 0) {
				int index, event;
				float at[3];
				for (int n = 0; nth < 0 && HostTalkCharacter(n, &index, &event, at); n++)
					if (index == step.talk) nth = n, memcpy(to, at, sizeof to);
				there = nth >= 0;
			}
			if (there) {
				// on the player's own side of it; for a talk character the first of sixteen directions from there
				// round that is in its outer box and not its inner one, where the trigger talks to it
				float dx = f[0] - to[0], dz = f[2] - to[2];
				float turn = atan2f(dx, dz), at[3] = {};
				bool found = false;
				for (int k = 0; k < 16 && !found; k++) {
					float a = turn + (float)((k + 1) / 2) * (k % 2 ? 1.0f : -1.0f) * 3.14159265f / 8;
					at[0] = to[0] + sinf(a) * step.distance, at[1] = to[1], at[2] = to[2] + cosf(a) * step.distance;
					found = nth < 0 || HostTalkInside(nth, at) == 1;
					turn = found ? a : turn;
				}
				if (!found) {
					HostLog("script %d: %s: no place %g from it is in its outer box alone", step.line, step.text.c_str(), step.distance);
					End(4, "script: no place near");
				}
				// (the game's angle: 65536 a turn, 0 towards +z, a quarter towards +x)
				int angle = (int)((turn + 3.14159265f) * 32768.0f / 3.14159265f);
				done = HostPlayerPlace(at, angle) != 0;
				if (done) HostLog("script %d: %s: at %.2f %.2f %.2f %d, facing %.2f %.2f %.2f", step.line, step.text.c_str(), at[0], at[1], at[2], angle, to[0], to[1], to[2]);
			}
			if (!done && now - s_since > 30) {
				HostLog("script %d: %s: no player or no such talk character in 30 s. On screen: %s", step.line, step.text.c_str(), Shown().c_str());
				End(4, "script: nobody to put near");
			}
		} else if (step.verb == "where") {
			float f[5], at[3];
			int i[5], index, event;
			if (HostPlayerState(f, i)) HostLog("script %d: player at %.2f %.2f %.2f %d", step.line, f[0], f[1], f[2], i[1]);
			else HostLog("script %d: no player", step.line);
			for (int n = 0; HostTalkCharacter(n, &index, &event, at); n++)
				HostLog("script %d: talk %d (event %d) at %.2f %.2f %.2f%s", step.line, index, event, at[0], at[1], at[2],
				        HostPlayerState(f, i) && HostTalkInside(n, f) ? HostTalkInside(n, f) == 2 ? ": the player is in its inner box" : ": the player is in its outer box" : "");
			HostLog("script %d: on screen: %s", step.line, Shown().c_str());
			done = true;
		} else if (step.verb == "say") {
			done = HostNetSay(step.text.c_str() + 4) != 0;
			if (done) HostLog("script %d: %s", step.line, step.text.c_str());
			else if (now - s_since > 30) {
				HostLog("script %d: %s: not online in 30 s, or no line of chat. On screen: %s", step.line, step.text.c_str(), Shown().c_str());
				End(4, "script: nobody to say it to");
			}
		} else if (step.verb == "key" || step.verb == "wheel") {
			HostLog("script %d: %s", step.line, step.text.c_str());
			if (step.verb == "key") HostTestKey(KeyOf(step.button));
			else HostTestWheel(step.distance);
			done = true;
		} else if (step.verb == "shot") {
			HostShotNow();
			done = true;
		} else if (step.verb == "log") {
			HostLog("script %d: %s", step.line, step.text.c_str() + 3);
			done = true;
		} else if (step.verb == "exit") {
			HostLog("script %d: exit at %.2f s", step.line, now);
			End(0, "script: exit");
		}
		if (!done) return;
		s_step++, s_phase = 0, s_since = -1;
		s_seen.clear();
		if (step.verb == "press" || step.verb == "hold" || step.verb == "each") return;   // (the game has a tick of the pad let go)
	}
	if (s_step == s_steps.size()) {
		s_step++;
		HostLog("script: its last step is done at %.2f s; the game goes on", now);
	}
}

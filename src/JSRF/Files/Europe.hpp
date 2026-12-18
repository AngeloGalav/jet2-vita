/* Port: the menus' texts of a European disc (Europe.cpp). */
#ifndef EUROPE_HPP
#define EUROPE_HPP

// The tables of EuropeTables.inc that the game hands over where it uses them: a function's statics, which nothing
// outside the function can name
enum eEUROPE {
#define EUROPE_BUILD(...)
#define EUROPE_ROWS(name, ...)
#define EUROPE_PAUSE(name, ...)
#define EUROPE_FLAT(name, ...)
#define EUROPE_RADIO(name, ...)
#define EUROPE_LOCAL(name, ...) EUROPE_##name,
#define EUROPE_LABELS(name, ...) EUROPE_##name,
#include "EuropeTables.inc"
#undef EUROPE_BUILD
#undef EUROPE_ROWS
#undef EUROPE_PAUSE
#undef EUROPE_FLAT
#undef EUROPE_RADIO
#undef EUROPE_LOCAL
#undef EUROPE_LABELS
	EUROPE_COUNT
};

// Gives every table of the game that is a global its texts of the language chosen. Once, before the game starts.
void EuropeTexts();
// A flat table of a function's (a text a language, or a few): the same table, its texts of the language chosen put in
// the first time.
char ** EuropeFlat(eEUROPE table, char ** texts);
// A list of labels of a function's, each with its language: the list to draw, the game's own or one made of the
// European executable's labels of the language chosen.
void * EuropeLabels(eEUROPE table, void * labels);

#endif

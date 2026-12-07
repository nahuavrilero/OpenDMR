#ifndef AMATEUR_CALLSIGN_H
#define AMATEUR_CALLSIGN_H

#include <stdbool.h>

#define AMATEUR_CALLSIGN_SIZE 11 // the ten characters available in the YSF source field, plus NUL

bool amateur_callsign_normalize(const char *text, char call[AMATEUR_CALLSIGN_SIZE]);
bool amateur_callsign_strip_portable(char call[AMATEUR_CALLSIGN_SIZE]);
const char *amateur_callsign_entity(const char *text); // approximate issuing entity, or NULL

#endif

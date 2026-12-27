#ifndef AUTO_TRACKER_FLAG_WATCH_H
#define AUTO_TRACKER_FLAG_WATCH_H

#include "flags.h"

/* Logs every story event bit, every changed byte of the player part of the save (charts, map, items; a byte that changes
 * more than a few times is a counter such as rupees or play time, and is left out), and every switch, item or chest bit of the stage in play that changes, so the flag a
 * check sets can be read from wwhd.log. Call it once per frame. */
void flag_watch_update(void);

/* The comparison on its own (the first call after a new save or stage only takes a baseline), for the native test. */
void flag_watch_compare(const unsigned char* events, const unsigned char* player, const TrackerFlags* flags);

#endif

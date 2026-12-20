#ifndef AUTO_TRACKER_LOGIC_H
#define AUTO_TRACKER_LOGIC_H

#include "logic_data.h"

/* Result of one check under the randomizer's logic. */
enum {
    CHECK_UNAVAILABLE = 0,
    CHECK_POSSIBLE = 1,  /* reachable only if the items the save cannot show (charts, trade items...) are held */
    CHECK_AVAILABLE = 2  /* reachable with what the save shows */
};

/*
 * have_sure[i]: how many of logic item i the save proves.
 * have_most[i]: the most the player could hold (for items the save cannot show: a large number).
 * state[l] receives CHECK_* for every location l (LG_LOCS of them).
 */
void logic_evaluate(const short* have_sure, const short* have_most, unsigned char* state);

/* Name of location l / of region r, from the packed string table. */
const char* logic_location_name(unsigned int l);
const char* logic_region_name(unsigned int r);

#endif

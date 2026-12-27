#ifndef AUTO_TRACKER_CHECKS_H
#define AUTO_TRACKER_CHECKS_H

#include <stdbool.h>

#include "logic.h"

/*
 * The tracker's view of the world: which checks the player can do with the items in the save.
 * checks_update() is cheap when nothing changed; it rescans the save and re-evaluates the logic only when the
 * items or the option "Checks to track" changed.
 */
void checks_update(void);

/* True while a save file is loaded and the table below is valid. */
bool checks_loaded(void);

/* True when location l is one of the checks the chosen scope tracks. */
bool checks_in_scope(unsigned int l);

/* CHECK_AVAILABLE or CHECK_UNAVAILABLE for location l (CHECK_UNAVAILABLE out of scope or already done). */
unsigned int checks_state(unsigned int l);

/* Counts over the checks in scope. */
unsigned int checks_total(void);
unsigned int checks_available(void);
unsigned int checks_done(void);  /* the checks in scope the player has done (they stay in the total) */

/* The same per region (LG_REGIONS of them). */
unsigned int checks_region_total(unsigned int r);
unsigned int checks_region_available(unsigned int r);

/* How many of LG_ item i the save proves (0 when nothing is loaded or i is out of range). */
int checks_item(unsigned int i);

/* Increases whenever the answers above may have changed. */
unsigned int checks_revision(void);

#endif

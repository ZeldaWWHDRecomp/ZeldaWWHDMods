#ifndef AUTO_TRACKER_ITEMS_H
#define AUTO_TRACKER_ITEMS_H

#include <stdbool.h>

#include "logic_data.h"

/*
 * Reads the save file in play and fills, for every logic item (LG_ITEMS of them):
 *   sure[i]  how many of it the save proves the player has;
 *   most[i]  the most the player could have: equal to sure for everything the save shows, and large for items the
 *            save cannot show (treasure charts, Tingle statues, trading-quest items). Small keys are the keys in
 *            hand plus the key doors already opened (the game removes a key from the save when a door uses it).
 * Returns false while no save file is loaded.
 */
bool read_items_from_save(short* sure, short* most);

#endif

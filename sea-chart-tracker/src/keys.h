#ifndef AUTO_TRACKER_KEYS_H
#define AUTO_TRACKER_KEYS_H

/*
 * Small keys used up by key doors leave the save, so the keys a player has found in a dungeon are the keys in hand plus
 * the key doors already opened. A key door's lock sets a stage switch when it opens; the table below lists those switches.
 * The numbers come from the game's own stage files (the keyshut / keyS12 doors; dev/dump_chest_table.py --doors).
 *
 * dungeon: 0 Dragon Roost Cavern, 1 Forbidden Woods, 2 Tower of the Gods, 3 Earth Temple, 4 Wind Temple.
 */
#define KEYS_DUNGEONS 5

/* How many of the dungeon's key doors are open, given its 16 switch bytes (the stage record's bytes 4..0x13). */
int keys_opened_doors(int dungeon, const volatile unsigned char* switch_bytes);

#endif

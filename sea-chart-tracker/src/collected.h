#ifndef AUTO_TRACKER_COLLECTED_H
#define AUTO_TRACKER_COLLECTED_H

#include <stdbool.h>

/*
 * Which checks the player has already done, learned from the game with no help from the player.
 *
 * chest_table.h (built into the mod, the same for every region) says where each chest is kept: its stage and save
 * flag. A chest the game opens is collected on the spot (the chest hook calls collected_note_chest), and so is any
 * chest whose flag is set in the stage being played, or a boss whose heart container flag is set. Collected checks are
 * kept per save file and seed in collected-<key>.bin so they stay collected in other stages and next time.
 *
 * The item a chest held when it opened is remembered too: a treasure chart, Tingle statue, letter or dungeon small key
 * found in a chest is an item the save cannot show later (the game spends keys), so the logic can use it as a known item.
 */

/* The game loaded a save file (a hook on its file loading): the snapshot of its save count is brought back. */
void collected_note_file_load(void);

/* True when at least one check can be detected. */
bool collected_ready(void);

/* Reads the save flags and updates the collected set; true when it changed. Cheap when nothing changed. */
bool collected_update(void);

/* True when logic location l is collected. */
bool collected_is(unsigned int l);

unsigned int collected_count(void);

/* Raises the known items by those found in collected chests. Called with the arrays the save scan produced. */
void collected_apply_items(short* sure, short* most);

/* The game opened a chest (chest_tracker.c): logs how its stage, room, flag and item compare with the table. */
void collected_note_chest(unsigned int params, unsigned int reward, int room);

/* Which save file (and seed) the mod is following: 0 until a file is loaded. Files of the mod that belong to one save
 * file are named from it, see collected_file_name. */
unsigned int collected_file_key(void);
unsigned char collected_letters(const unsigned char* bag); /* the Delivery Bag items seen so far (see collected.c) */
void collected_file_name(char* out, const char* prefix, unsigned int key);

/* Forget everything collected (a new file, or the option "Reset collected checks"). */
void collected_note_salvage(unsigned int save_number, int room);
void collected_note_octo(int room, int save_number);
bool collected_note_named(const char* name);
void collected_reset(void);

#endif

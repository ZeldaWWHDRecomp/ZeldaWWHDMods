#ifndef AUTO_TRACKER_FLAGS_H
#define AUTO_TRACKER_FLAGS_H

#include <stdbool.h>

/* The save flags collected.c turns into collected checks. */
#define FLAGS_DUNGEONS 6 /* stage records 2..7: Dragon Roost Cavern .. Wind Temple (2 is the Forsaken Fortress) */

typedef struct {
    char stage[9];          /* the stage in play ("sea", "M_NewD2", ...) */
    int stage_no;           /* its save stage number, -1 when none */
    unsigned int chests;    /* chest-opened bits of the stage in play (the working copy) */
    unsigned int switches[4]; /* its switch bits */
    unsigned int items;     /* its item-pickup bits (mItem) */
    unsigned char dungeon_work; /* dungeon byte of the stage in play */
    unsigned char dungeon[FLAGS_DUNGEONS]; /* dungeon byte of stage records 2..7, bit 4 = heart container */
    unsigned int dungeon_chests[FLAGS_DUNGEONS];
    unsigned int dungeon_items[FLAGS_DUNGEONS]; /* item-pickup bits (mItem) of stage records 2..7 */
} TrackerFlags;

#define FLAGS_EVENT_BYTES 256 /* the story event bytes (dSv_event_c) */

/* Copies the 256 story event bytes; false when no save file is loaded. */
bool read_event_flags(unsigned char* out);

#define FLAGS_PLAYER_BYTES 0x380 /* the player part of the save, before the stage records */

/* Copies the player part of the save (items, charts, map and other player data); false when no save file is loaded. */
bool read_player_region(unsigned char* out);
/* The file's player name (17 bytes, NUL padded): the same for the life of a save file. */
bool read_player_name(unsigned char* out);
bool read_save_slot(unsigned char* out);
bool read_save_count(unsigned int* out);
/* The tracker's marker in the save file's unused bytes (see flags.c): false when there is none yet. */
bool read_save_marker(unsigned int* seq);
void write_save_marker(unsigned int seq);

/* Fills `out` from the save; false when no save file is loaded. */
bool read_stage_flags(TrackerFlags* out);

#endif

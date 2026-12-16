#include "flags.h"
#include "wwhd_guest.h"
#include "wwhd/save.h"
#include "wwhd/data.h"

#define FLAGS_OFFSET_EVENTS       0x624  /* dSv_event_c, relative to the save info */
#define FLAGS_OFFSET_STAGE_TABLE   0x380
#define FLAGS_STAGE_RECORD_SIZE   0x24
#define FLAGS_OFFSET_WORKING_STAGE     0x778
#define FLAGS_OFFSET_STAGE_NUMBER 0x79C
#define FLAGS_PLAY_STAGE_NAME_OFFSET   0x5134 /* dStage_startStage_c name[8] in the play object */


typedef volatile const unsigned char* SaveBytes;

static unsigned int read_save_u32(SaveBytes d, unsigned int o) {
    return ((unsigned int)d[o] << 24) | ((unsigned int)d[o + 1] << 16) | ((unsigned int)d[o + 2] << 8) | d[o + 3];
}

/* The save's stage record layout (offsets within a record): chest u32 at 0, switches at 4..0x13, mItem at 0x14,
 * dungeon item byte at 0x21. Pure on a save pointer so it can be tested natively. */
static void flags_fill_from_save(SaveBytes d, const char* stage, TrackerFlags* out) {
    unsigned int i, k;

    for (i = 0; i < 8; i++) {
        out->stage[i] = stage ? stage[i] : '\0';
    }
    out->stage[8] = '\0';
    out->stage_no = (signed char)d[FLAGS_OFFSET_STAGE_NUMBER];
    out->chests = read_save_u32(d, FLAGS_OFFSET_WORKING_STAGE);
    for (k = 0; k < 4; k++) {
        out->switches[k] = read_save_u32(d, FLAGS_OFFSET_WORKING_STAGE + 4 + 4 * k);
    }
    out->items = read_save_u32(d, FLAGS_OFFSET_WORKING_STAGE + 0x14);
    out->dungeon_work = d[FLAGS_OFFSET_WORKING_STAGE + 0x21];
    for (i = 0; i < FLAGS_DUNGEONS; i++) {
        unsigned int rec = FLAGS_OFFSET_STAGE_TABLE + (i + 2) * FLAGS_STAGE_RECORD_SIZE;

        out->dungeon[i] = d[rec + 0x21];
        out->dungeon_chests[i] = read_save_u32(d, rec);
        out->dungeon_items[i] = read_save_u32(d, rec + 0x14);
    }
}

bool read_stage_flags(TrackerFlags* out) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    u8* play;

    if (base == 0 || dComIfGs_player_status_a.max_life < 12 || dComIfGs_player_status_a.max_life > 80) {
        return false;
    }
    play = wwhd_play_get();
    flags_fill_from_save((SaveBytes)(base + WWHD_OFFSET_save_info), play ? (const char*)(play + FLAGS_PLAY_STAGE_NAME_OFFSET) : 0, out);
    return true;
}

bool read_event_flags(unsigned char* out) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    SaveBytes d;
    unsigned int i;

    if (base == 0 || dComIfGs_player_status_a.max_life < 12 || dComIfGs_player_status_a.max_life > 80) {
        return false;
    }
    d = (SaveBytes)(base + WWHD_OFFSET_save_info);
    for (i = 0; i < FLAGS_EVENT_BYTES; i++) {
        out[i] = d[FLAGS_OFFSET_EVENTS + i];
    }
    return true;
}

#define FLAGS_OFFSET_PLAYER_NAME 0x15Cu /* dSv_save_c mInfo (0x148) + mPlayerName (0x14) */

bool read_player_name(unsigned char* out) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    SaveBytes d;
    unsigned int i;

    if (base == 0 || dComIfGs_player_status_a.max_life < 12 || dComIfGs_player_status_a.max_life > 80) {
        return false;
    }
    d = (SaveBytes)(base + WWHD_OFFSET_save_info);
    for (i = 0; i < 17; i++) {
        out[i] = d[FLAGS_OFFSET_PLAYER_NAME + i];
    }
    return true;
}

#define FLAGS_OFFSET_SAVE_SLOT 0x1290u /* dSv_info_c mDataNum: the save slot the game was started from */

bool read_save_slot(unsigned char* out) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);

    if (base == 0 || dComIfGs_player_status_a.max_life < 12 || dComIfGs_player_status_a.max_life > 80) {
        return false;
    }
    *out = ((SaveBytes)(base + WWHD_OFFSET_save_info))[FLAGS_OFFSET_SAVE_SLOT];
    return true;
}

/* The tracker's marker lives in the 17 unused bytes after the player name (mInfo + 0x25): 'A' 'T', a 32-bit counter and an
 * xor check byte. The game saves it with the rest of the file and loads it back, so after a load it holds the counter of the
 * last save, which tells the mod which checks were only done since then. */
#define FLAGS_OFFSET_MARKER 0x16Du /* mInfo (0x148) + 0x25 */

bool read_save_marker(unsigned int* seq) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    SaveBytes d;

    if (base == 0 || dComIfGs_player_status_a.max_life < 12 || dComIfGs_player_status_a.max_life > 80) {
        return false;
    }
    d = (SaveBytes)(base + WWHD_OFFSET_save_info);
    if (d[FLAGS_OFFSET_MARKER] != 'A' || d[FLAGS_OFFSET_MARKER + 1] != 'T' ||
        (unsigned char)(d[FLAGS_OFFSET_MARKER + 2] ^ d[FLAGS_OFFSET_MARKER + 3] ^ d[FLAGS_OFFSET_MARKER + 4] ^ d[FLAGS_OFFSET_MARKER + 5]) != d[FLAGS_OFFSET_MARKER + 6]) {
        return false;
    }
    *seq = read_save_u32(d, FLAGS_OFFSET_MARKER + 2);
    return true;
}

void write_save_marker(unsigned int seq) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    volatile unsigned char* d;

    if (base == 0 || dComIfGs_player_status_a.max_life < 12 || dComIfGs_player_status_a.max_life > 80) {
        return;
    }
    d = (volatile unsigned char*)(base + WWHD_OFFSET_save_info) + FLAGS_OFFSET_MARKER;
    d[0] = 'A';
    d[1] = 'T';
    d[2] = (unsigned char)(seq >> 24);
    d[3] = (unsigned char)(seq >> 16);
    d[4] = (unsigned char)(seq >> 8);
    d[5] = (unsigned char)seq;
    d[6] = (unsigned char)(d[2] ^ d[3] ^ d[4] ^ d[5]);
}

#define FLAGS_OFFSET_SAVE_COUNT 0x158u /* dSv_player_info_c mSaveCount (u16, big endian): 0 on a new file, +1 on every save */

bool read_save_count(unsigned int* out) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    SaveBytes d;

    if (base == 0 || dComIfGs_player_status_a.max_life < 12 || dComIfGs_player_status_a.max_life > 80) {
        return false;
    }
    d = (SaveBytes)(base + WWHD_OFFSET_save_info);
    *out = ((unsigned int)d[FLAGS_OFFSET_SAVE_COUNT] << 8) | d[FLAGS_OFFSET_SAVE_COUNT + 1];
    return true;
}

bool read_player_region(unsigned char* out) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    SaveBytes d;
    unsigned int i;

    if (base == 0 || dComIfGs_player_status_a.max_life < 12 || dComIfGs_player_status_a.max_life > 80) {
        return false;
    }
    d = (SaveBytes)(base + WWHD_OFFSET_save_info);
    for (i = 0; i < FLAGS_PLAYER_BYTES; i++) {
        out[i] = d[i];
    }
    return true;
}

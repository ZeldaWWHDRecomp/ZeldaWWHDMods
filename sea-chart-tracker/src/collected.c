#include "collected.h"
#include "atlog.h"
#include "flags.h"
#include "logic.h"
#include "permalink.h"
#include "wwhd_guest.h"

#ifdef AT_TEST_TABLE
#include AT_TEST_TABLE /* the native test supplies its own table */
#else
#include "chest_table.h"
#endif

#define CT_MAX (AT_CHEST_COUNT + AT_BOSS_COUNT + AT_EVENT_COUNT + AT_TREASURE_COUNT + AT_ITEM_COUNT)
#define CT_SAVE_MAX (4 + LG_LOCS * 9)
#define CT_FILE_WITH_SEQ 0x80000000u /* set in the count of a file written by an earlier version, whose records carry a number that is ignored now */
#define CT_NO_ITEM 0xFFu

typedef struct {
    unsigned short loc;
    unsigned char kind; /* 1 chest, 2 boss, 3 story event bits, 4 sunken treasure (flag = its sea room), 5 dungeon item pickup (flag = bit of mItem) */
    unsigned char flag; /* chest: save flag; boss: dungeon stage record */
    signed char room;   /* chest: only this room (>= 0), or any (-1) */
    unsigned short params; /* chest: low 16 bits of the actor parameters when two chests share a flag and room; 0 = any */
    char stage[8];
    unsigned short selectors[2]; /* kind 3: event bits that must all be set */
} CtRec;

static CtRec collected_chest_records[CT_MAX];
static unsigned int collected_total;
static bool collected_table_loaded;
static unsigned int collected_hashes[LG_LOCS]; /* FNV-1a of every check's name, to match the entries of a saved set */
static unsigned int collected_key;      /* which file's set is in memory (0 = none yet): hash of the player name and the seed name */
static unsigned int collected_name_hash, collected_seed_hash;
static unsigned char collected_done_flags[LG_LOCS];
static bool collected_snapshot_due; /* the set has a new key: take a snapshot of it at the file's save count */
static bool collected_restore_due; /* a file was just followed: its set is taken back to the snapshot of its save count */
/* The game loaded a save file into memory (the file select, or Continue after a game over): even when it is the same file
 * with the same save count, what was done since its last save is gone, so the snapshot of its count is brought back. */
void collected_note_file_load(void) {
    collected_restore_due = true;
}

static unsigned char letters_seen; /* Delivery Bag items the bag has shown (bit n = item 0x98 + n) */
static unsigned int letters_key, letters_serial;
static unsigned char collected_item_ids[LG_LOCS]; /* the item a collected chest held, when seen opening; else CT_NO_ITEM */
static unsigned int collected_done_total;
static unsigned char collected_learned_items[LG_ITEMS];
static unsigned char collected_learned_previous[LG_ITEMS];
static bool collected_needs_save;
static TrackerFlags collected_last_stage;
static unsigned char collected_last_events[FLAGS_EVENT_BYTES];
static bool collected_have_last_stage;

static unsigned int hash_location_name(const char* s) {
    unsigned int h = 0x811C9DC5u;

    while (*s) {
        h = (h ^ (unsigned char)*s++) * 0x01000193u;
    }
    return h;
}

static unsigned int read_big_endian_u32(const unsigned char* p) {
    return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) | ((unsigned int)p[2] << 8) | p[3];
}

static bool stage_name_matches(const char* a, const char* b) {
    unsigned int i;

    for (i = 0; i < 8; i++) {
        char x = a[i], y = b[i];

        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x != y) {
            return false;
        }
        if (x == '\0') {
            return true;
        }
    }
    return true;
}

/* The item-pickup bit `flag` of a dungeon stage: in the saved record, or in the working copy while the player is inside it. */
static bool item_pickup_is_set(const TrackerFlags* f, const char* stage, unsigned int flag) {
    static const char* const names[FLAGS_DUNGEONS] = {"", "M_NewD2", "kindan", "Siren", "M_Dai", "kaze"}; /* stage records 2..7 */
    unsigned int i;

    for (i = 1; i < FLAGS_DUNGEONS; i++) {
        if (stage_name_matches(stage, names[i])) {
            unsigned int bits = f->dungeon_items[i];

            if (stage_name_matches(stage, f->stage)) {
                bits |= f->items;
            }
            return (bits >> flag) & 1u;
        }
    }
    return false;
}

/* Rebuilds the counts of items found in collected chests. */
static void collected_recount(void) {
    unsigned int i;

    for (i = 0; i < LG_ITEMS; i++) {
        collected_learned_previous[i] = collected_learned_items[i];
        collected_learned_items[i] = 0;
    }
    collected_done_total = 0;
    for (i = 0; i < LG_LOCS; i++) {
        unsigned short idx;

        if (!collected_done_flags[i]) {
            continue;
        }
        collected_done_total++;
        idx = lg_game_item[collected_item_ids[i]];
        if (collected_item_ids[i] != CT_NO_ITEM && idx < LG_ITEMS && collected_learned_items[idx] < 255) {
            collected_learned_items[idx]++;
        }
    }
    for (i = 0; i < LG_ITEMS; i++) {
        if (collected_learned_items[i] != collected_learned_previous[i]) {
            autotracker_log_int("items", "known item count changed, logic item index ", (int)i);
            autotracker_log_int("items", "  now counted from opened chests: ", collected_learned_items[i]);
        }
    }
}

static void collected_load_table(void) {
    unsigned int i, j;

    collected_table_loaded = true;
    for (i = 0; i < LG_LOCS; i++) {
        collected_hashes[i] = hash_location_name(logic_location_name(i));
        collected_item_ids[i] = CT_NO_ITEM;
    }
    for (i = 0; i < AT_CHEST_COUNT; i++) {
        for (j = 0; j < LG_LOCS; j++) {
            if (collected_hashes[j] == at_chests[i].hash) {
                CtRec* c = &collected_chest_records[collected_total++];
                unsigned int k;

                c->loc = (unsigned short)j;
                c->kind = 1;
                c->flag = at_chests[i].flag;
                c->room = at_chests[i].room;
                c->params = at_chests[i].params;
                for (k = 0; k < 8; k++) {
                    c->stage[k] = at_chests[i].stage[k];
                }
                break;
            }
        }
    }
    autotracker_log_int("table", "chests in the built-in table: ", AT_CHEST_COUNT);
    autotracker_log_int("table", "  matched to tracked locations: ", (int)collected_total);
    for (i = 0; i < AT_BOSS_COUNT; i++) {
        for (j = 0; j < LG_LOCS; j++) {
            if (collected_hashes[j] == at_bosses[i].hash) {
                CtRec* c = &collected_chest_records[collected_total++];

                c->loc = (unsigned short)j;
                c->kind = 2;
                c->flag = at_bosses[i].stage_id;
                c->room = -1;
                c->params = 0;
                c->stage[0] = '\0';
                break;
            }
        }
    }
    for (i = 0; i < AT_EVENT_COUNT; i++) {
        for (j = 0; at_events[i].hash != 0 && j < LG_LOCS; j++) {
            if (collected_hashes[j] == at_events[i].hash) {
                CtRec* c = &collected_chest_records[collected_total++];

                c->loc = (unsigned short)j;
                c->kind = 3;
                c->flag = 0;
                c->room = -1;
                c->params = 0;
                c->stage[0] = '\0';
                c->selectors[0] = at_events[i].selectors[0];
                c->selectors[1] = at_events[i].selectors[1];
                break;
            }
        }
    }
    for (i = 0; i < AT_TREASURE_COUNT; i++) {
        for (j = 0; at_treasures[i].hash != 0 && j < LG_LOCS; j++) {
            if (collected_hashes[j] == at_treasures[i].hash) {
                CtRec* c = &collected_chest_records[collected_total++];

                c->loc = (unsigned short)j;
                c->kind = 4;
                c->flag = at_treasures[i].room;
                c->room = -1;
                c->params = 0;
                c->stage[0] = '\0';
                c->selectors[0] = c->selectors[1] = 0;
                break;
            }
        }
    }
    for (i = 0; i < AT_ITEM_COUNT; i++) {
        for (j = 0; at_items[i].hash != 0 && j < LG_LOCS; j++) {
            if (collected_hashes[j] == at_items[i].hash) {
                CtRec* c = &collected_chest_records[collected_total++];
                unsigned int k;

                c->loc = (unsigned short)j;
                c->kind = 5;
                c->flag = at_items[i].flag;
                c->room = -1;
                c->params = 0;
                for (k = 0; k < 8; k++) {
                    c->stage[k] = at_items[i].stage[k];
                }
                c->selectors[0] = c->selectors[1] = 0;
                break;
            }
        }
    }
    autotracker_log_int("table", "chests, bosses, events, sunken treasures and item pickups that can be detected: ", (int)collected_total);
    if (AT_CHEST_COUNT == 0) {
        autotracker_log("table", "this build has no chest table yet (dev/dump_chest_table.py, dev/gen_chest_table.py): only bosses are detected");
    }
}

/* "<prefix><key as 8 hex digits>.bin" (prefix at most 12 characters; out holds 24). */
void collected_file_name(char* out, const char* prefix, unsigned int key) {
    static const char hex[] = "0123456789abcdef";
    unsigned int i, n = 0;

    for (; prefix[n]; n++) {
        out[n] = prefix[n];
    }
    for (i = 0; i < 8; i++) {
        out[n++] = hex[(key >> (28 - 4 * i)) & 15u];
    }
    out[n++] = '.';
    out[n++] = 'b';
    out[n++] = 'i';
    out[n++] = 'n';
    out[n] = '\0';
}

static unsigned int collected_slot_key; /* 0 until the save slot has been read, then slot + 1 */

unsigned int collected_file_key(void) {
    return collected_key;
}

static unsigned int collected_new_file_count;

/* Reads a saved set from `name` into memory (checks the table does not know are dropped); the number of checks read, or -1 when the file is missing or unreadable. */
static void collected_clear_set(void) {
    unsigned int i;

    for (i = 0; i < LG_LOCS; i++) {
        collected_done_flags[i] = 0;
        collected_item_ids[i] = CT_NO_ITEM;
    }
}

/* Reads a saved set from `name` into memory (checks the table does not know are dropped); the number of checks read, or -1
 * when the file is missing or unreadable. With `snapshot_count` (a snapshot, see below) the file starts with the save count
 * it was taken at, which must match, and the set in memory is replaced; nothing is touched when the file does not fit. */
static int collected_read_set(const char* name, int snapshot_count) {
    static unsigned char file[CT_SAVE_MAX + 2];
    unsigned int i, j, got, m, step = 5, o = snapshot_count >= 0 ? 2u : 0u;
    int r = (int)wwhd_file_read(name, file, CT_SAVE_MAX + 2);

    if (r < 0) {
        return -1;
    }
    got = (unsigned int)r;
    if (got < o || (o && (((unsigned int)file[0] << 8) | file[1]) != (unsigned int)snapshot_count)) {
        return -1;
    }
    got -= o;
    m = got >= 4 ? read_big_endian_u32(file + o) : LG_LOCS + 1;
    if (m & CT_FILE_WITH_SEQ) {
        step = 9;
        m &= ~CT_FILE_WITH_SEQ;
    }
    if (m > LG_LOCS || got != 4 + m * step) {
        autotracker_log_text("table", name, " has an unknown format and was ignored", "");
        return -1;
    }
    if (o) {
        collected_clear_set();
    }
    for (i = 0; i < m; i++) {
        unsigned int h = read_big_endian_u32(file + o + 4 + i * step);

        for (j = 0; j < LG_LOCS; j++) {
            if (collected_hashes[j] == h) {
                collected_done_flags[j] = 1;
                collected_item_ids[j] = file[o + 8 + i * step];
            }
        }
    }
    return (int)m;
}

/* With `snapshot_count` the file starts with that save count (2 bytes). */
static void collected_write_set(const char* name, int snapshot_count) {
    static unsigned char out[CT_SAVE_MAX + 2];
    unsigned int i, n = 0, o = snapshot_count >= 0 ? 2u : 0u;

    if (o) {
        out[0] = (unsigned char)((unsigned int)snapshot_count >> 8);
        out[1] = (unsigned char)snapshot_count;
    }
    for (i = 0; i < LG_LOCS; i++) {
        if (collected_done_flags[i]) {
            unsigned int h = collected_hashes[i];

            out[o + 4 + n * 5] = (unsigned char)(h >> 24);
            out[o + 5 + n * 5] = (unsigned char)(h >> 16);
            out[o + 6 + n * 5] = (unsigned char)(h >> 8);
            out[o + 7 + n * 5] = (unsigned char)h;
            out[o + 8 + n * 5] = collected_item_ids[i];
            n++;
        }
    }
    out[o] = (unsigned char)(n >> 24);
    out[o + 1] = (unsigned char)(n >> 16);
    out[o + 2] = (unsigned char)(n >> 8);
    out[o + 3] = (unsigned char)n;
    wwhd_file_write(name, out, o + 4 + n * 5);
}

/* The set is saved under the current file's key; before a save file is known there is nothing to save it under. */
static void collected_save_to_disk(void) {
    char name[24];

    if (collected_key == 0) {
        collected_needs_save = true;
        return;
    }
    collected_file_name(name, "collected-", collected_key);
    collected_write_set(name, -1);
}

/* A check was done now. */
static void collected_mark(unsigned int loc) {
    collected_done_flags[loc] = 1;
}

/* Taking back what was not saved, without writing anything into the save: every time the game saves (the save count of the
 * file goes up) the set is copied to a snapshot named after that count, and when a file is loaded, or its count goes down,
 * the snapshot of its count replaces the set, so everything done after that save is dropped again. The snapshots of one
 * file go round a ring of 16 names (the count is kept inside the file), so an older save than that has none and keeps
 * what is there. A file seen for the first time with no snapshot gets one of what is there. */
#define SNAP_RING 16u

static void collected_snapshot_name(char* out, char kind, unsigned int key, unsigned int count) {
    static const char hex[] = "0123456789abcdef";
    char prefix[5];

    prefix[0] = 's';
    prefix[1] = kind;
    prefix[2] = hex[count % SNAP_RING];
    prefix[3] = '-';
    prefix[4] = '\0';
    collected_file_name(out, prefix, key);
}

static void letters_file_name(char* name);

static unsigned char letters_current(void) {
    unsigned char b = 0;
    char name[24];

    if (letters_key != 0 && letters_key == collected_slot_key) {
        return letters_seen;
    }
    if (collected_slot_key != 0) {
        letters_file_name(name);
        if (wwhd_file_read(name, &b, 1) == 1) {
            return (unsigned char)(b & 31u);
        }
    }
    return 0;
}

static void collected_snapshot_take(unsigned int count) {
    char name[24];
    unsigned char b[3];

    collected_snapshot_name(name, 'c', collected_key, count);
    collected_write_set(name, (int)count);
    if (collected_slot_key != 0) {
        b[0] = (unsigned char)(count >> 8);
        b[1] = (unsigned char)count;
        b[2] = letters_current();
        collected_snapshot_name(name, 'l', collected_slot_key, count);
        wwhd_file_write(name, b, sizeof b);
    }
}

static void letters_put(unsigned char mask);

/* False when this count has no snapshot (nothing is changed then). */
static bool collected_snapshot_restore(unsigned int count) {
    char name[24];
    unsigned char b[3];

    collected_snapshot_name(name, 'c', collected_key, count);
    if (collected_read_set(name, (int)count) < 0) {
        return false;
    }
    if (collected_slot_key != 0) {
        collected_snapshot_name(name, 'l', collected_slot_key, count);
        if (wwhd_file_read(name, b, sizeof b) == (s32)sizeof b && (((unsigned int)b[0] << 8) | b[1]) == count) {
            letters_put(b[2]);
        }
    }
    collected_recount();
    collected_needs_save = true;
    return true;
}

/* Which save file is loaded: its player name and the seed (the permalink's seed name, when one is known) key the
 * collected set, so a second file, or the same player name with another seed, has its own set. The mod follows the file
 * on every step. When the seed becomes known for the file in play (a permalink pasted later), the checks done so far
 * move to the new key instead of being lost. The first set ever found (the old single collected.bin) goes to the first
 * file seen. */
static void collected_follow_key(void) {
    unsigned char name[17];
    const Permalink* seed = seed_settings();
    unsigned int i, name_hash = 0x811C9DC5u, seed_hash = 0, key;
    char file[24];
    unsigned char slot = 0;

    if (!read_player_name(name)) {
        return;
    }
    if (read_save_slot(&slot)) {
        collected_slot_key = (unsigned int)slot + 1u;
    }
    /* two files with the same name and seed still differ by their slot */
    for (i = 0; i < 17; i++) {
        name_hash = (name_hash ^ name[i]) * 0x01000193u;
    }
    name_hash = (name_hash ^ slot) * 0x01000193u;
    if (seed) {
        seed_hash = hash_location_name(seed->seed);
    }
    key = name_hash ^ (seed_hash * 0x9E3779B1u);
    if (key == 0) {
        key = 1;
    }
    if (key == collected_key) {
        return;
    }

    if (collected_key != 0) {
        collected_save_to_disk(); /* the file we are leaving */
    }
    collected_file_name(file, "collected-", key);
    if (collected_key != 0 && collected_name_hash == name_hash) {
        /* the same file (slot and player name), so only the seed changed: a permalink pasted later, or corrected. What
         * was collected stays, under the new seed; the set of the old seed is emptied so it is not taken up again. */
        static const unsigned char empty[4] = {0, 0, 0, 0};
        char old_file[24];

        collected_file_name(old_file, "collected-", collected_key);
        wwhd_file_write(old_file, empty, sizeof empty);
        autotracker_log("collect", "the seed of this file changed: collected checks kept");
        collected_snapshot_due = true; /* the snapshots of the old seed are not this key's */
    } else {
        collected_clear_set();
        collected_restore_due = true;
        if (collected_read_set(file, -1) < 0 && collected_key == 0 && collected_read_set("collected.bin", -1) > 0) {
            static const unsigned char empty[4] = {0, 0, 0, 0};

            /* from before the sets were kept per file: the first file seen takes them, a later one starts empty */
            autotracker_log("table", "the checks of the old collected.bin go to this file");
            wwhd_file_write("collected.bin", empty, sizeof empty);
        }
    }
    autotracker_log_int("table", "save slot: ", (int)slot);
    collected_key = key;
    collected_name_hash = name_hash;
    collected_seed_hash = seed_hash;
    collected_recount();
    collected_needs_save = true;
    autotracker_log_int("table", "collected checks of this file and seed: ", (int)collected_done_total);
}

/* The save count of the file (mSaveCount) tells the mod what the game does with it. 0 is a new file, which starts empty even
 * in a slot used before. A count that went up by a save takes a snapshot of the set; a file seen for the first time, or a
 * count that went down (an older save was loaded), brings back the snapshot of its count. */
static void collected_follow_count(void) {
    static int last_count = -1;
    unsigned int count;
    bool due = collected_restore_due;

    if (!read_save_count(&count) || collected_key == 0) {
        return;
    }
    collected_restore_due = false;
    if (count == 0) {
        if (last_count != 0 || due) {
            collected_clear_set();
            collected_recount();
            collected_needs_save = true;
            collected_new_file_count++;
            autotracker_log("table", "a new save file was started: its collected checks start empty");
        }
    } else if (due || (int)count < last_count) {
        if (collected_snapshot_restore(count)) {
            autotracker_log_int("collect", "the snapshot of save count was brought back: ", (int)count);
        } else {
            autotracker_log_int("table", "no snapshot for save count, the checks stay as they are: ", (int)count);
            collected_snapshot_take(count);
        }
        collected_snapshot_due = false;
    } else if ((int)count > last_count || collected_snapshot_due) {
        collected_snapshot_take(count); /* the game saved */
        collected_snapshot_due = false;
    }
    last_count = (int)count;
}

static void collected_follow_file(void) {
    collected_follow_key();
    collected_follow_count();
}

static void collected_prepare(void) {
    if (!collected_table_loaded) {
        collected_load_table();
    }
    collected_follow_file();
}

/* Delivery Bag letters and the Cabana Deed (item ids 0x98 to 0x9C). An item leaves the bag once it is handed over, so every
 * one the bag has shown is remembered (letters-<slot>.bin, one byte: a bit mask) and counts as held. The mask is part of
 * the snapshots (see collected_snapshot_take), so a load of an older save forgets the items received after it. */
#define LETTERS 5

static void letters_file_name(char* name) {
    collected_file_name(name, "letters-", collected_slot_key);
}

static void letters_save(void) {
    char name[24];

    if (letters_key == 0) {
        return;
    }
    letters_file_name(name);
    wwhd_file_write(name, &letters_seen, 1);
}

/* A snapshot brought the mask of its save count back. */
static void letters_put(unsigned char mask) {
    mask &= 31u;
    if (letters_key != 0 && letters_key == collected_slot_key) {
        letters_seen = mask;
        letters_save();
    } else if (collected_slot_key != 0) {
        char name[24];

        letters_file_name(name);
        wwhd_file_write(name, &mask, 1);
    }
}

/* `bag` is the 8 item ids of the Delivery Bag; the result has bit n set when item 0x98 + n is held or was shown by the bag. */
unsigned char collected_letters(const unsigned char* bag) {
    unsigned int n;
    bool changed = false;
    unsigned char before;

    collected_prepare();
    if (collected_slot_key != letters_key) { /* another save slot: its own letters */
        unsigned char b = 0;
        char name[24];

        letters_key = collected_slot_key;
        letters_seen = 0;
        if (letters_key != 0) {
            letters_file_name(name);
            if (wwhd_file_read(name, &b, 1) >= 1) {
                letters_seen = (unsigned char)(b & 31u);
            }
        }
    }
    if (letters_serial != collected_new_file_count) { /* a new save file was started in this slot: no letters yet */
        letters_serial = collected_new_file_count;
        letters_seen = 0;
        changed = true;
    }
    before = letters_seen;
    for (n = 0; n < 8; n++) {
        unsigned int id = bag[n];

        if (id >= 0x98 && id < 0x98 + LETTERS) {
            letters_seen |= (unsigned char)(1u << (id - 0x98));
        }
    }
    if (letters_seen != before) {
        autotracker_log_int("items", "delivery items seen in the bag (bit mask, saved): ", letters_seen);
        changed = true;
    }
    if (changed) {
        letters_save();
    }
    return letters_seen;
}

/* The game opened a chest: collect its check at once, and remember what it held. */
void collected_note_chest(unsigned int params, unsigned int reward, int room) {
    TrackerFlags f;
    unsigned int flag = (params >> 7) & 0x1Fu, i;

    collected_prepare();
    if (!read_stage_flags(&f)) {
        autotracker_log("chest", "save flags not readable right now");
        return;
    }
    for (i = 0; i < collected_total; i++) {
        if (collected_chest_records[i].kind == 1 && collected_chest_records[i].flag == flag && stage_name_matches(collected_chest_records[i].stage, f.stage) &&
            (collected_chest_records[i].room < 0 || collected_chest_records[i].room == room) &&
            (collected_chest_records[i].params == 0 || collected_chest_records[i].params == (params & 0xFFFFu))) {
            unsigned short loc = collected_chest_records[i].loc;

            if (!collected_done_flags[loc] || collected_item_ids[loc] == CT_NO_ITEM) {
                autotracker_log_text("collect", "chest opened: ", logic_location_name(loc), "");
                collected_mark(loc);
                collected_item_ids[loc] = (unsigned char)reward;
                collected_recount();
                collected_save_to_disk();
            }
            return;
        }
    }
    autotracker_log_text("chest", "not in the built-in table, stage ", f.stage, "");
    autotracker_log_hex("chest", "  parameters: ", params);
    autotracker_log_int("chest", "  flag: ", (int)flag);
    autotracker_log_int("chest", "  room: ", room);
}

/* A treasure was salvaged in sea room `room` (island N is room N): collect its check. */
void collected_note_salvage(unsigned int save_number, int room) {
    unsigned int i;

    collected_prepare();
    for (i = 0; i < collected_total; i++) {
        CtRec* c = &collected_chest_records[i];

        if (c->kind == 4 && c->flag == room) {
            if (!collected_done_flags[c->loc]) {
                autotracker_log_text("collect", "sunken treasure: ", logic_location_name(c->loc), "");
                collected_mark(c->loc);
                collected_item_ids[c->loc] = CT_NO_ITEM;
                collected_recount();
                collected_save_to_disk();
            }
            return;
        }
    }
    autotracker_log_int("salvage", "no sunken treasure of the table in sea room ", room);
    autotracker_log_int("salvage", "  chart save number: ", (int)save_number);
}

static bool same_text(const char* a, const char* b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* Marks the check called `name` as done (a check a rule in byte_rules.c or the salvage code recognised); false when there is no such check. */
bool collected_note_named(const char* name) {
    unsigned int l;

    for (l = 0; l < LG_LOCS; l++) {
        if (same_text(logic_location_name(l), name)) {
            if (!collected_done_flags[l]) {
                autotracker_log_text("collect", "done: ", name, "");
                collected_mark(l);
                collected_item_ids[l] = CT_NO_ITEM;
                collected_recount();
                collected_save_to_disk();
            }
            return true;
        }
    }
    return false;
}

/* A kind 2 salvage (a Big Octo's reward, or a gunboat's drop) in sea room `room` (island N is room N; seen at rooms 16
 * and 36). Rock Spire Isle has two gunboats in room 16: the southeast one is the check (chart save number 0), the
 * other (number 1) is not. -1 below means any save number. */
void collected_note_octo(int room, int save_number) {
    static const struct { int room, save_number; const char* name; } octos[] = {
        {6, -1, "Seven Star Isles - Big Octo"},
        {16, 0, "Rock Spire Isle - Defeat Southeast Gunboat"},
        {17, -1, "Tingle Island - Big Octo"},
        {20, -1, "Fire Mountain - Big Octo"},
        {33, -1, "Private Oasis - Big Octo"},
        {36, -1, "Diamond Steppe Island - Big Octo"},
    };
    unsigned int i;

    for (i = 0; i < sizeof octos / sizeof octos[0]; i++) {
        if (octos[i].room == room && (octos[i].save_number < 0 || octos[i].save_number == save_number) &&
            collected_note_named(octos[i].name)) {
            return;
        }
    }
    autotracker_log_int("salvage", "no Big Octo or gunboat check for this salvage in sea room ", room);
}

bool collected_ready(void) {
    return collected_total > 0;
}

bool collected_is(unsigned int l) {
    return l < LG_LOCS && collected_done_flags[l];
}

unsigned int collected_count(void) {
    return collected_done_total;
}

void collected_reset(void) {
    unsigned int i;

    for (i = 0; i < LG_LOCS; i++) {
        collected_done_flags[i] = 0;
        collected_item_ids[i] = CT_NO_ITEM;
    }
    collected_recount();
    collected_needs_save = true;
    /* the snapshots hold the old set: none of them may bring it back, so they are made unusable and a new one of the
     * empty set is taken */
    if (collected_key != 0) {
        static const unsigned char unusable[2] = {0xFF, 0xFF};
        char name[24];
        unsigned int r;

        for (r = 0; r < SNAP_RING; r++) {
            collected_snapshot_name(name, 'c', collected_key, r);
            wwhd_file_write(name, unusable, sizeof unusable);
        }
        collected_snapshot_due = true;
    }
    autotracker_log("collect", "all collected checks forgotten");
}

/* True when every story event bit of the selectors is set (selector: event byte << 8 | mask). */
static bool event_bits_are_set(const unsigned char* events, const unsigned short* selectors) {
    unsigned int s;

    for (s = 0; s < 2; s++) {
        unsigned int selector = selectors[s];

        if (selector != 0 && (events[selector >> 8] & (selector & 0xFFu)) != (selector & 0xFFu)) {
            return false;
        }
    }
    return true;
}

bool collected_update(void) {
    TrackerFlags f;
    unsigned char events[FLAGS_EVENT_BYTES];
    unsigned int i;
    bool changed = false;

    collected_prepare();
    if (!read_stage_flags(&f) || !read_event_flags(events)) {
        return false;
    }
    if (collected_have_last_stage) {
        const unsigned char* a = (const unsigned char*)&f;
        const unsigned char* b = (const unsigned char*)&collected_last_stage;
        bool same = true;

        for (i = 0; i < sizeof f && same; i++) {
            same = a[i] == b[i];
        }
        for (i = 0; i < FLAGS_EVENT_BYTES && same; i++) {
            same = events[i] == collected_last_events[i];
        }
        if (same && !collected_needs_save) {
            return false;
        }
    }
    collected_last_stage = f;
    for (i = 0; i < FLAGS_EVENT_BYTES; i++) {
        collected_last_events[i] = events[i];
    }
    collected_have_last_stage = true;

    for (i = 0; i < collected_total; i++) {
        CtRec* c = &collected_chest_records[i];
        bool done = false;

        if (collected_done_flags[c->loc]) {
            continue;
        }
        if (c->kind == 1 && c->room >= 0) {
            continue; /* a Great Sea room chest: its flag is per room, so only the chest hook can tell */
        }
        if (c->kind == 1) {
            done = f.stage_no >= 0 && stage_name_matches(c->stage, f.stage) && ((f.chests >> c->flag) & 1u);
        } else if (c->kind == 2 && c->flag >= 2 && c->flag < 2 + FLAGS_DUNGEONS) {
            done = (f.dungeon[c->flag - 2] >> 4) & 1u;
        } else if (c->kind == 3) {
            done = event_bits_are_set(events, c->selectors);
        } else if (c->kind == 5) {
            done = item_pickup_is_set(&f, c->stage, c->flag);
        }
        if (done) {
            collected_mark(c->loc);
            collected_item_ids[c->loc] = CT_NO_ITEM;
            changed = true;
            if (c->kind == 3) {
                autotracker_log_check_with_values("collect", "story event bits set: ", logic_location_name(c->loc), "selector 1 ", c->selectors[0], "selector 2 ", c->selectors[1]);
            } else if (c->kind == 5) {
                autotracker_log_check_with_values("collect", "item pickup flag set in the save: ", logic_location_name(c->loc), "flag ", c->flag, "stage number ", f.stage_no);
            } else if (c->kind == 1) {
                autotracker_log_check_with_values("collect", "chest flag set in the save: ", logic_location_name(c->loc), "flag ", c->flag, "stage number ", f.stage_no);
            } else {
                autotracker_log_check_with_values("collect", "boss heart container taken: ", logic_location_name(c->loc), "stage ", c->flag,
                             "dungeon byte ", f.dungeon[c->flag - 2]);
            }
        }
    }
    if (changed || collected_needs_save) {
        collected_recount();
        collected_save_to_disk();
        collected_needs_save = false;
    }
    return changed;
}

void collected_apply_items(short* sure, short* most) {
    unsigned int i;

    for (i = 0; i < LG_ITEMS; i++) {
        if (collected_learned_items[i] > sure[i]) {
            sure[i] = collected_learned_items[i];
        }
        if (most[i] < sure[i]) {
            most[i] = sure[i];
        }
    }
}

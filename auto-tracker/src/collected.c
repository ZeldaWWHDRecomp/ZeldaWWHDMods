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
#define CT_FILE_WITH_SEQ 0x80000000u /* set in the count of a file whose records carry the sequence number */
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
static unsigned int collected_seq[LG_LOCS]; /* when each check was collected: 0 for old ones, else a counter the save file remembers too (see collected_reconcile) */
static unsigned int collected_top_seq;
static bool collected_marker_written; /* this file carries the mod's marker (or is a loaded save that should have one) */
static bool collected_baseline; /* the first scan after a file is followed: what the save already holds counts as saved */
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

unsigned int collected_new_file_serial(void) {
    return collected_new_file_count;
}

unsigned int collected_slot_file_key(void) {
    return collected_slot_key;
}

/* Reads a saved set from `name` into memory (checks the table does not know are dropped); the number of checks read, or -1 when the file is missing or unreadable. */
static int collected_read_set(const char* name) {
    static unsigned char file[CT_SAVE_MAX];
    unsigned int i, j, got, m, step = 5;
    int r = (int)wwhd_file_read(name, file, CT_SAVE_MAX);

    if (r < 0) {
        return -1;
    }
    got = (unsigned int)r;
    m = got >= 4 ? read_big_endian_u32(file) : LG_LOCS + 1;
    if (m & CT_FILE_WITH_SEQ) {
        step = 9;
        m &= ~CT_FILE_WITH_SEQ;
    }
    if (m > LG_LOCS || got != 4 + m * step) {
        autotracker_log_text("table", name, " has an unknown format and was ignored", "");
        return -1;
    }
    for (i = 0; i < m; i++) {
        unsigned int h = read_big_endian_u32(file + 4 + i * step);

        for (j = 0; j < LG_LOCS; j++) {
            if (collected_hashes[j] == h) {
                collected_done_flags[j] = 1;
                collected_item_ids[j] = file[8 + i * step];
                collected_seq[j] = step == 9 ? read_big_endian_u32(file + 9 + i * step) : 0;
                if (collected_seq[j] > collected_top_seq) {
                    collected_top_seq = collected_seq[j];
                }
            }
        }
    }
    return (int)m;
}

static void collected_clear_set(void) {
    unsigned int i;

    for (i = 0; i < LG_LOCS; i++) {
        collected_done_flags[i] = 0;
        collected_item_ids[i] = CT_NO_ITEM;
        collected_seq[i] = 0;
    }
    collected_top_seq = 0;
}

static void collected_write_set(const char* name) {
    static unsigned char out[CT_SAVE_MAX];
    unsigned int i, n = 0;

    for (i = 0; i < LG_LOCS; i++) {
        if (collected_done_flags[i]) {
            unsigned int h = collected_hashes[i];

            out[4 + n * 9] = (unsigned char)(h >> 24);
            out[5 + n * 9] = (unsigned char)(h >> 16);
            out[6 + n * 9] = (unsigned char)(h >> 8);
            out[7 + n * 9] = (unsigned char)h;
            out[8 + n * 9] = collected_item_ids[i];
            out[9 + n * 9] = (unsigned char)(collected_seq[i] >> 24);
            out[10 + n * 9] = (unsigned char)(collected_seq[i] >> 16);
            out[11 + n * 9] = (unsigned char)(collected_seq[i] >> 8);
            out[12 + n * 9] = (unsigned char)collected_seq[i];
            n++;
        }
    }
    out[0] = (unsigned char)((n | CT_FILE_WITH_SEQ) >> 24);
    out[1] = (unsigned char)(n >> 16);
    out[2] = (unsigned char)(n >> 8);
    out[3] = (unsigned char)n;
    wwhd_file_write(name, out, 4 + n * 9);
}

/* The set is saved under the current file's key; before a save file is known there is nothing to save it under. */
static void collected_save_to_disk(void) {
    char name[24];

    if (collected_key == 0) {
        collected_needs_save = true;
        return;
    }
    collected_file_name(name, "collected-", collected_key);
    collected_write_set(name);
}

/* A check was done now: it gets the next number, and the save file's marker (see read_save_marker) is set to it, so a save
 * that happens afterwards keeps the number, and a load of an older save brings back a smaller one. */
static void collected_put_marker(void) {
    write_save_marker(collected_top_seq);
    collected_marker_written = true;
}

static void collected_mark(unsigned int loc) {
    collected_done_flags[loc] = 1;
    collected_seq[loc] = ++collected_top_seq;
    collected_put_marker();
}

/* A check found in the save's own flags while the file is first scanned: it is in the loaded game, so it has the number of
 * the save's marker (0 when there is none) and is never taken back. */
static void collected_mark_loaded(unsigned int loc) {
    unsigned int marker = 0;

    read_save_marker(&marker);
    collected_done_flags[loc] = 1;
    collected_seq[loc] = marker;
}

/* The game was loaded from a save older than some checks: the marker it brings back is smaller than their numbers, so
 * they were done after that save and are not in the game any more. Nothing happens while the save has no marker yet
 * (it gets one with the first check done, and keeps it from the next save on). */
static bool collected_reconcile(void) {
    unsigned int marker, count, i;
    bool dropped = false, absent = false;

    if (!read_save_marker(&marker)) {
        /* A loaded save without the marker is older than every number given so far (the marker is put into each file
         * as soon as the mod sees it, so a save made since then has one): all of those checks were done after it. */
        if (!collected_marker_written || !read_save_count(&count) || count == 0) {
            return false;
        }
        marker = 0;
        absent = true;
    }
    for (i = 0; i < LG_LOCS; i++) {
        if (collected_done_flags[i] && collected_seq[i] > marker) {
            autotracker_log_text("collect", "not in the loaded save, collected again later: ", logic_location_name(i), "");
            collected_done_flags[i] = 0;
            collected_item_ids[i] = CT_NO_ITEM;
            collected_seq[i] = 0;
            dropped = true;
        }
    }
    if (dropped) {
        collected_top_seq = marker;
        collected_recount();
        collected_needs_save = true;
    }
    if (absent) {
        collected_put_marker();
    }
    return dropped;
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
    unsigned char probe[4], slot = 0;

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
    if (collected_key != 0 && collected_name_hash == name_hash && collected_seed_hash == 0 && seed_hash != 0 &&
        wwhd_file_read(file, probe, sizeof probe) < 0) {
        /* the same file, and its seed is known now: keep what was collected */
        autotracker_log("collect", "the seed of this file is known now: collected checks kept");
    } else {
        collected_clear_set();
        if (collected_read_set(file) < 0 && collected_key == 0 && collected_read_set("collected.bin") > 0) {
            static const unsigned char empty[4] = {0, 0, 0, 0};

            /* from before the sets were kept per file: the first file seen takes them, a later one starts empty */
            autotracker_log("table", "the checks of the old collected.bin go to this file");
            wwhd_file_write("collected.bin", empty, sizeof empty);
        }
    }
    autotracker_log_int("table", "save slot: ", (int)slot);
    {
        unsigned int marker = 0;

        if (read_save_marker(&marker)) {
            autotracker_log_int("table", "save marker found, number ", (int)marker);
        } else {
            autotracker_log("table", "no save marker in this file yet");
        }
    }
    {
        unsigned int count = 0;

        /* a saved file (count above 0) is expected to carry the marker; collected_reconcile deals with one that does not */
        collected_marker_written = read_save_count(&count) && count > 0;
    }
    collected_baseline = true;
    collected_key = key;
    collected_name_hash = name_hash;
    collected_seed_hash = seed_hash;
    collected_recount();
    collected_needs_save = true;
    autotracker_log_int("table", "collected checks of this file and seed: ", (int)collected_done_total);
}

/* A new save file has a save count of 0 until its first save, a loaded one never does. Seeing 0 after anything else
 * (another file, the title screen, nothing yet) means a new file was started: its checks start empty even if the slot,
 * name and seed are the same as an older file's. */
static void collected_follow_new_file(void) {
    static int last_count = -1;
    unsigned int count, marker;

    if (!read_save_count(&count)) {
        return;
    }
    /* Two new files in a row both show 0, but the first one carries the marker the mod wrote into it (see
     * write_save_marker) and the second one does not: a check was done in the game before, so this file is another. */
    if (count == 0 && collected_key != 0 && (last_count != 0 || (collected_top_seq > 0 && !read_save_marker(&marker)))) {
        collected_clear_set();
        collected_recount();
        collected_needs_save = true;
        collected_new_file_count++;
        autotracker_log("table", "a new save file was started: its collected checks start empty");
        collected_put_marker();
    }
    last_count = (int)count;
}

static void collected_follow_file(void) {
    collected_follow_key();
    collected_follow_new_file();
}

static void collected_prepare(void) {
    if (!collected_table_loaded) {
        collected_load_table();
    }
    collected_follow_file();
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
        collected_seq[i] = 0;
    }
    collected_top_seq = 0;
    collected_recount();
    collected_needs_save = true;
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
    if (collected_reconcile()) {
        changed = true;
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
            if (collected_baseline) {
                collected_mark_loaded(c->loc);
            } else {
                collected_mark(c->loc);
            }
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
    collected_baseline = false;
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

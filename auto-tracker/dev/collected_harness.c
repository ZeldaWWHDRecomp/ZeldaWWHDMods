/* Native test for src/collected.c: host file services read/write real files in a folder (argv[1]); the save flags are
 * whatever the script on stdin says.
 *   flags STAGE STAGE_NO CHESTS_HEX D2 D3 D4 D5 D6 D7   set the pretend save flags and run collected_update
 *   event BYTE VALUE_HEX                                set a story event byte and run collected_update
 *   salvage SAVE_NUMBER ROOM                                collected_note_salvage
 *   octo ROOM SAVE_NUMBER                                   collected_note_octo (a kind 2 salvage)
 *   items GAME_ITEM_ID                                  print the logic item index and its known count
 *   chest PARAMS REWARD ROOM                                collected_note_chest (the log goes to stderr)
 *   list                                                print the collected checks
 *   name TEXT                                           the save file's player name (default Link)
 *   seed TEXT                                           the seed name the permalink gave (none until set)
 *   reset                                               collected_reset */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include "wwhd_guest.h"
#include "../src/logic.c"
#include "../src/flags.h"
#include "../src/permalink.h"

static const char* dir;
static TrackerFlags state;

s32 wwhd_file_read(const char* name, void* buf, u32 size) {
    char path[512];
    FILE* f;
    size_t n;

    snprintf(path, sizeof path, "%s/%s", dir, name);
    f = fopen(path, "rb");
    if (!f) return -1;
    n = fread(buf, 1, size, f);
    fclose(f);
    return (s32)n;
}
s32 wwhd_file_write(const char* name, const void* buf, u32 size) {
    char path[512];
    FILE* f;

    snprintf(path, sizeof path, "%s/%s", dir, name);
    f = fopen(path, "wb");
    if (!f) return -1;
    fwrite(buf, 1, size, f);
    fclose(f);
    return (s32)size;
}
void wwhd_log(const char* m) { fprintf(stderr, "[guestmod:auto-tracker] %s\n", m); }
void wwhd_log_int(const char* l, int v) { fprintf(stderr, "[log] %s = %d\n", l, v); }

bool read_stage_flags(TrackerFlags* out) { *out = state; return true; }
static unsigned char events[FLAGS_EVENT_BYTES];
bool read_event_flags(unsigned char* out) { memcpy(out, events, sizeof events); return true; }
static unsigned char player_name[17] = "Link";
bool read_player_name(unsigned char* out) { memcpy(out, player_name, 17); return true; }
static unsigned char save_slot;
static unsigned int save_count = 1;
bool read_save_count(unsigned int* out) { *out = save_count; return true; }
bool read_save_slot(unsigned char* out) { *out = save_slot; return true; }
/* a loaded file normally carries the marker of an earlier session: a high number, so nothing is taken back */
static bool live_marker_set = true, disk_marker_set = true;
static unsigned int live_marker = 0x7FFFFFFFu, disk_marker = 0x7FFFFFFFu;
bool read_save_marker(unsigned int* seq) { *seq = live_marker; return live_marker_set; }
void write_save_marker(unsigned int seq) { live_marker = seq; live_marker_set = true; }
static Permalink seed_data;
static bool have_seed_data;
const Permalink* seed_settings(void) { return have_seed_data ? &seed_data : 0; }
#include "../src/collected.c"

int main(int argc, char** argv) {
    char cmd[32];

    if (argc < 2) return 2;
    dir = argv[1];
    while (scanf("%31s", cmd) == 1) {
        if (!strcmp(cmd, "flags")) {
            char stage[16];
            unsigned int chests, i; int d[6];

            memset(&state, 0, sizeof state);
            if (scanf("%15s %d %x %i %i %i %i %i %i", stage, &state.stage_no, &chests, &d[0], &d[1], &d[2], &d[3], &d[4], &d[5]) != 9) return 3;
            strncpy(state.stage, stage, 8);
            state.chests = chests;
            for (i = 0; i < 6; i++) state.dungeon[i] = (unsigned char)d[i];
            {
                bool changed = collected_update();

                printf("changed %d count %u\n", changed, collected_count());
            }
        } else if (!strcmp(cmd, "pickup")) {
            /* pickup STAGE STAGE_NO WORKING_ITEM_BITS RECORD_INDEX RECORD_ITEM_BITS: item-pickup bits of the stage in play and of one stage record (index 0..5 = records 2..7) */
            char stage[16];
            unsigned int working, record, index;

            memset(&state, 0, sizeof state);
            if (scanf("%15s %d %x %u %x", stage, &state.stage_no, &working, &index, &record) != 5 || index >= 6) return 3;
            strncpy(state.stage, stage, 8);
            state.items = working;
            state.dungeon_items[index] = record;
            {
                bool changed = collected_update();

                printf("changed %d count %u\n", changed, collected_count());
            }
        } else if (!strcmp(cmd, "salvage")) {
            unsigned int save_number; int room;

            if (scanf("%i %d", &save_number, &room) != 2) return 3;
            collected_note_salvage(save_number, room);
        } else if (!strcmp(cmd, "octo")) {
            int room, save_number;

            if (scanf("%d %d", &room, &save_number) != 2) return 3;
            collected_note_octo(room, save_number);
        } else if (!strcmp(cmd, "event")) {
            unsigned int byte, value;
            bool changed;

            if (scanf("%u %i", &byte, &value) != 2 || byte >= FLAGS_EVENT_BYTES) return 3;
            events[byte] = (unsigned char)value;
            changed = collected_update();
            printf("changed %d count %u\n", changed, collected_count());
        } else if (!strcmp(cmd, "items")) {
            unsigned int id;
            short sure[LG_ITEMS], most[LG_ITEMS];
            unsigned int i;

            if (scanf("%u", &id) != 1) return 3;
            for (i = 0; i < LG_ITEMS; i++) { sure[i] = 0; most[i] = i < LG_TRACKED ? 0 : 99; }
            collected_apply_items(sure, most);
            i = lg_game_item[id & 255];
            printf("item %u idx %d sure %d\n", id, i < LG_ITEMS ? (int)i : -1, i < LG_ITEMS ? sure[i] : -1);
        } else if (!strcmp(cmd, "chest")) {
            unsigned int params, reward;
            int room;

            if (scanf("%i %i %i", &params, &reward, &room) != 3) return 3;
            collected_note_chest(params, reward, room);
        } else if (!strcmp(cmd, "list")) {
            unsigned int i;

            for (i = 0; i < LG_LOCS; i++) if (collected_is(i)) printf("done %s\n", logic_location_name(i));
        } else if (!strcmp(cmd, "name") || !strcmp(cmd, "seed")) {
            char text[48];

            if (scanf("%47s", text) != 1) return 3;
            if (cmd[0] == 'n') {
                memset(player_name, 0, sizeof player_name);
                strncpy((char*)player_name, text, 16);
            } else {
                memset(&seed_data, 0, sizeof seed_data);
                strncpy(seed_data.seed, text, sizeof seed_data.seed - 1);
                have_seed_data = true;
            }
        } else if (!strcmp(cmd, "save")) { /* the game writes the file: its marker goes to disk */
            disk_marker = live_marker;
            disk_marker_set = live_marker_set;
        } else if (!strcmp(cmd, "load")) { /* the game loads the file from disk */
            live_marker = disk_marker;
            live_marker_set = disk_marker_set;
            collected_update();
            printf("loaded count %u\n", collected_count());
        } else if (!strcmp(cmd, "nomarker")) { /* the file in memory and the one on disk are saves made before the mod put its marker in */
            live_marker_set = disk_marker_set = false;
            live_marker = disk_marker = 0;
        } else if (!strcmp(cmd, "newgame")) { /* the game starts a new file: nothing in its save, not even the marker */
            live_marker = 0;
            live_marker_set = false;
        } else if (!strcmp(cmd, "saves")) {
            if (scanf("%u", &save_count) != 1) return 3;
        } else if (!strcmp(cmd, "slot")) {
            unsigned int v;

            if (scanf("%u", &v) != 1) return 3;
            save_slot = (unsigned char)v;
        } else if (!strcmp(cmd, "reset")) {
            collected_reset();
            collected_update(); /* the mod does this on the same frame; it saves the reset */
            printf("reset count %u\n", collected_count());
        }
    }
    printf("ready %d\n", collected_ready());
    return 0;
}

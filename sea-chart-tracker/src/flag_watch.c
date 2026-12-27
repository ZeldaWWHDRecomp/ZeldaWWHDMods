#include "flag_watch.h"
#include "atlog.h"

/*
 * Logs which save flags change while you play (off unless the option is switched on; the checks that already have a flag do not need it). Doing a check once then shows which flag it sets:
 *   [watch] event bit set: selector 0x1A04 (byte 26, mask 0x04) in stage sea
 * "selector" is the form wwhd_save_event_test() takes (event byte in the high byte, mask in the low byte).
 *   [watch] save byte 0x1A5: 0x00000000 -> 0x00000002 in stage sea
 * Changes caused by moving to another stage are not logged; the first frame of a stage only takes a baseline.
 */

#define WATCH_COUNTER_LIMIT 8 /* a byte that changes more often than this is a counter, not a flag */

static unsigned char watch_events[FLAGS_EVENT_BYTES];
static TrackerFlags watch_flags;
static unsigned char watch_player[FLAGS_PLAYER_BYTES];
static unsigned char watch_player_changes[FLAGS_PLAYER_BYTES];
static bool watch_have_events;
static bool watch_have_flags;
static unsigned long long watch_option_revision = 0xFFFFFFFFFFFFFFFFull;
static int watch_enabled = 0;

static void log_watch_line(const char* what, unsigned int number, const char* detail, unsigned int detail_number, const char* stage) {
    char line[AT_LOG_MAX];
    unsigned int n = append_text_to_buffer(line, 0, "[watch] ");

    n = append_text_to_buffer(line, n, what);
    n = append_text_to_buffer(line, n, ": ");
    n = append_int_to_buffer(line, n, (int)number);
    if (detail) {
        n = append_text_to_buffer(line, n, " ");
        n = append_text_to_buffer(line, n, detail);
        n = append_int_to_buffer(line, n, (int)detail_number);
    }
    n = append_text_to_buffer(line, n, " in stage ");
    append_text_to_buffer(line, n, stage);
    wwhd_log(line);
}

static void log_changed_bits(const char* kind, unsigned int before, unsigned int after, unsigned int first_bit, const char* stage) {
    unsigned int changed = before ^ after, bit;

    for (bit = 0; bit < 32; bit++) {
        if (changed & (1u << bit)) {
            char what[40];
            unsigned int n = append_text_to_buffer(what, 0, kind);

            append_text_to_buffer(what, n, (after & (1u << bit)) ? " bit set" : " bit cleared");
            log_watch_line(what, first_bit + bit, 0, 0, stage);
        }
    }
}

static bool same_stage_name(const char* a, const char* b) {
    unsigned int i;

    for (i = 0; i < 8; i++) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

void flag_watch_compare(const unsigned char* events, const unsigned char* player, const TrackerFlags* flags) {
    unsigned int i, bit;
    bool same_stage = watch_have_flags && same_stage_name(watch_flags.stage, flags->stage);

    if (watch_have_events) {
        for (i = 0; i < FLAGS_EVENT_BYTES; i++) {
            unsigned int changed = (unsigned int)(events[i] ^ watch_events[i]);

            for (bit = 0; changed && bit < 8; bit++) {
                if (changed & (1u << bit)) {
                    char line[AT_LOG_MAX];
                    unsigned int n = append_text_to_buffer(line, 0, "[watch] event bit ");

                    n = append_text_to_buffer(line, n, (events[i] & (1u << bit)) ? "set" : "cleared");
                    n = append_text_to_buffer(line, n, ": selector ");
                    n = append_hex_to_buffer(line, n, (i << 8) | (1u << bit));
                    n = append_text_to_buffer(line, n, " (byte ");
                    n = append_int_to_buffer(line, n, (int)i);
                    n = append_text_to_buffer(line, n, ", mask ");
                    n = append_hex_to_buffer(line, n, 1u << bit);
                    n = append_text_to_buffer(line, n, ") in stage ");
                    append_text_to_buffer(line, n, flags->stage);
                    wwhd_log(line);
                }
            }
        }
    }
    if (watch_have_events) {
        for (i = 0; i < FLAGS_PLAYER_BYTES; i++) {
            if (player[i] != watch_player[i] && watch_player_changes[i] < 255) {
                watch_player_changes[i]++;
                if (watch_player_changes[i] <= WATCH_COUNTER_LIMIT) {
                    char line[AT_LOG_MAX];
                    unsigned int n = append_text_to_buffer(line, 0, "[watch] save byte ");

                    n = append_hex_to_buffer(line, n, i);
                    n = append_text_to_buffer(line, n, ": ");
                    n = append_hex_to_buffer(line, n, watch_player[i]);
                    n = append_text_to_buffer(line, n, " -> ");
                    n = append_hex_to_buffer(line, n, player[i]);
                    n = append_text_to_buffer(line, n, " in stage ");
                    append_text_to_buffer(line, n, flags->stage);
                    wwhd_log(line);
                }
            }
        }
    }
    if (same_stage) {
        log_changed_bits("chest", watch_flags.chests, flags->chests, 0, flags->stage);
        log_changed_bits("item", watch_flags.items, flags->items, 0, flags->stage);
    }
    for (i = 0; i < FLAGS_EVENT_BYTES; i++) {
        watch_events[i] = events[i];
    }
    for (i = 0; i < FLAGS_PLAYER_BYTES; i++) {
        watch_player[i] = player[i];
    }
    watch_flags = *flags;
    watch_have_events = true;
    watch_have_flags = true;
}

void flag_watch_update(void) {
    unsigned long long revision = wwhd_config_changed("watch");
    unsigned char events[FLAGS_EVENT_BYTES];
    unsigned char player[FLAGS_PLAYER_BYTES];
    TrackerFlags flags;

    if (revision != watch_option_revision) {
        watch_option_revision = revision;
        watch_enabled = wwhd_config_bool("watch", 0);
        watch_have_events = false;
        watch_have_flags = false;
    }
    if (!watch_enabled) {
        return;
    }
    if (!read_event_flags(events) || !read_player_region(player) || !read_stage_flags(&flags)) {
        watch_have_events = false;
        watch_have_flags = false;
        return;
    }
    {
        /* diagnostic: the 256 story event bytes, once per loaded file, 32 bytes a line */
        static unsigned int dumped_key;
        unsigned int key = collected_file_key();
        if (key && key != dumped_key) {
            static const char hx[] = "0123456789ABCDEF";
            static char line[80];
            unsigned int r, c, k;
            dumped_key = key;
            for (r = 0; r < 8; r++) {
                k = 0;
                line[k++] = hx[(r * 32) >> 4 & 15]; line[k++] = hx[(r * 32) & 15]; line[k++] = ':';
                for (c = 0; c < 32; c++) { unsigned char b = events[r * 32 + c]; line[k++] = hx[b >> 4]; line[k++] = hx[b & 15]; }
                line[k] = 0;
                autotracker_log("events", line);
            }
        }
    }
    flag_watch_compare(events, player, &flags);
}

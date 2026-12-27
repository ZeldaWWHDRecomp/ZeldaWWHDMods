/* Native test for src/flag_watch.c. Reads commands on stdin; the log lines go to stdout.
 *   stage NAME             set the stage in play
 *   event BYTE VALUE_HEX   set one story event byte
 *   switch WORD VALUE_HEX  set one switch word (0..3) of the stage
 *   player OFFSET VALUE_HEX  set one byte of the player part of the save
 *   item VALUE_HEX         set the stage's item bits
 *   step                   run the comparison */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "wwhd_guest.h"
#include "../src/flag_watch.c"

void wwhd_log(const char* s) { puts(s); }
s32 wwhd_config_bool(const char* k, s32 d) { (void)k; return d; }
unsigned long long wwhd_config_changed(const char* k) { (void)k; return 1; }
bool read_event_flags(unsigned char* out) { (void)out; return false; }
bool read_player_region(unsigned char* out) { (void)out; return false; }
bool read_stage_flags(TrackerFlags* out) { (void)out; return false; }

int main(void) {
    char cmd[32], name[16];
    unsigned char events[FLAGS_EVENT_BYTES] = {0};
    unsigned char player[FLAGS_PLAYER_BYTES] = {0};
    TrackerFlags flags;
    unsigned int a, b;

    memset(&flags, 0, sizeof flags);
    while (scanf("%31s", cmd) == 1) {
        if (!strcmp(cmd, "stage") && scanf("%15s", name) == 1) {
            strncpy(flags.stage, name, 8);
        } else if (!strcmp(cmd, "event") && scanf("%u %i", &a, &b) == 2) {
            events[a] = (unsigned char)b;
        } else if (!strcmp(cmd, "switch") && scanf("%u %i", &a, &b) == 2) {
            flags.switches[a] = b;
        } else if (!strcmp(cmd, "item") && scanf("%i", &b) == 1) {
            flags.items = b;
        } else if (!strcmp(cmd, "player") && scanf("%u %i", &a, &b) == 2) {
            player[a] = (unsigned char)b;
        } else if (!strcmp(cmd, "step")) {
            flag_watch_compare(events, player, &flags);
            puts("--");
        }
    }
    return 0;
}

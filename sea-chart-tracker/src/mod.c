#include "wwhd_guest.h"
#include "wwhd/functions.h"

/*
 * Sea Chart Tracker. The tracking engine (logic, permalink, collected checks) is Auto Tracker 0.2.0 by StevGod
 * (MPL-2.0); the on-screen view (hud.c) is this mod's own.
 * The packager compiles only this file, so the rest of the mod is included here.
 * Order: the generated logic and its engine first, then what reads the save, then what shows and exports it.
 */
#include "logic.c"
#include "permalink.c"
#include "flags.c"
#include "collected.c"
#include "flag_watch.c"
#include "byte_rules.c"
#include "keys.c"
#include "items.c"
#include "checks.c"
#include "hud.c"
#include "inventory.c"
#include "chest_tracker.c"
#include "salvage_tracker.c"
#include "tracker.c"

WWHD_HOOK(WWHD_ADDR_daPy_Execute, auto_tracker_update, (void* link)) {
    tracker_update();
    hud_update(link);
}

WWHD_HOOK(0x024B63A8, auto_tracker_chest_open, (void* chest)) {
    chest_tracker_on_open(chest);
}

/* dSv_info_c::card_to_memory, after it ran: a save file was loaded (file select, Continue). Its save count can be the one
 * the mod saw before, so the mod is told. */
WWHD_HOOK_RETURN(WWHD_ADDR_dSv_info_c_card_to_memory, auto_tracker_file_loaded, (u32 info, u32 card, s32 slot)) {
    (void)info;
    (void)card;
    (void)slot;
    collected_note_file_load();
}

/* daSalvage_c::end_salvage: the treasure was brought up and its item taken. */
WWHD_HOOK(0x02465D30, auto_tracker_salvage_done, (void* salvage)) {
    salvage_tracker_on_done(salvage);
}

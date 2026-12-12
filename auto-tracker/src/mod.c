#include "wwhd_guest.h"
#include "wwhd/functions.h"

/*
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
#include "item_grid.c"
#include "hud.c"
#include "game_state.c"
#include "inventory.c"
#include "equipment.c"
#include "file_writer.c"
#include "chest_tracker.c"
#include "salvage_tracker.c"
#include "tracker.c"

WWHD_HOOK(WWHD_ADDR_daPy_Execute, auto_tracker_update, (void* link)) {
    (void)link;
    tracker_update();
    hud_register();
}

WWHD_HOOK(0x024B63A8, auto_tracker_chest_open, (void* chest)) {
    chest_tracker_on_open(chest);
}

/* daSalvage_c::end_salvage: the treasure was brought up and its item taken. */
WWHD_HOOK(0x02465D30, auto_tracker_salvage_done, (void* salvage)) {
    salvage_tracker_on_done(salvage);
}

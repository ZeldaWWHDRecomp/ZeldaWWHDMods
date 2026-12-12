#include "salvage_tracker.h"
#include "wwhd_guest.h"
#include "collected.h"
#include "atlog.h"

/* The game keeps the treasure being salvaged in a registry: mTagData_p points to it, mSalvageId is the slot in use.
 * A slot (dSalvage_info_c, 0x38 bytes, after a 4 byte header) holds the point's position and its save number, kind
 * and item. The hook reads the slot instead of the hooked function's argument. */
#define SALVAGE_REGISTRY_POINTER  0x10475634
#define SALVAGE_ACTIVE_ID         0x10475638
#define SALVAGE_REGISTRY_HEADER   4u
#define SALVAGE_SLOT_SIZE         0x38u
#define SALVAGE_SLOT_COUNT        160u
#define SALVAGE_SLOT_X            0x00u
#define SALVAGE_SLOT_Z            0x08u
#define SALVAGE_SLOT_ROOM         0x2Cu
#define SALVAGE_SLOT_SAVE_NUMBER  0x2Du
#define SALVAGE_SLOT_KIND         0x2Fu
#define SALVAGE_SLOT_ITEM         0x30u

#define SEA_SQUARE_SIZE 100000.0f /* one square of the Great Sea chart; island N is the Nth square, row by row */

static int round_to_square(float v)
{
    return (int)(v / SEA_SQUARE_SIZE + (v >= 0.0f ? 0.5f : -0.5f));
}

void salvage_tracker_on_done(void* unused)
{
    unsigned int registry = WWHD_GAME_DATA(SALVAGE_REGISTRY_POINTER, u32);
    int id = (int)WWHD_GAME_DATA(SALVAGE_ACTIVE_ID, s32);
    volatile u8* slot;
    float x, z;
    int column, row, room;

    (void)unused;
    if (registry == 0 || id < 0 || id >= (int)SALVAGE_SLOT_COUNT) {
        autotracker_log_int("salvage", "salvage ended but no registry slot is active, id ", id);
        return;
    }
    slot = (volatile u8*)(registry + SALVAGE_REGISTRY_HEADER + (unsigned int)id * SALVAGE_SLOT_SIZE);
    x = *(volatile float*)(slot + SALVAGE_SLOT_X);
    z = *(volatile float*)(slot + SALVAGE_SLOT_Z);
    column = round_to_square(x);
    row = round_to_square(z);
    room = (row + 3) * 7 + column + 3 + 1;
    autotracker_log_int("salvage", "done in sea room ", room);
    autotracker_log_int("salvage", "  chart save number: ", (int)slot[SALVAGE_SLOT_SAVE_NUMBER]);
    autotracker_log_int("salvage", "  kind: ", (int)slot[SALVAGE_SLOT_KIND]);
    autotracker_log_int("salvage", "  item: ", (int)slot[SALVAGE_SLOT_ITEM]);
    /* kind 0 is a sunken treasure (a chart's map); kind 2 is a Big Octo's reward or a gunboat's drop (the decompilation's salvage kinds) */
    if (slot[SALVAGE_SLOT_KIND] == 0) {
        collected_note_salvage(slot[SALVAGE_SLOT_SAVE_NUMBER], room);
    } else if (slot[SALVAGE_SLOT_KIND] == 2) {
        collected_note_octo(room, slot[SALVAGE_SLOT_SAVE_NUMBER]);
    } else {
        autotracker_log_int("salvage", "unhandled kind, not collecting anything: ", (int)slot[SALVAGE_SLOT_KIND]);
    }
}

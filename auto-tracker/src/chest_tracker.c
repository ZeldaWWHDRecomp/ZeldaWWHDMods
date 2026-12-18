#include "chest_tracker.h"
#include "wwhd_guest.h"
#include "collected.h"

/* the chest actor's vtable, a game data address the SDK translates for each region */
#define CHEST_VTABLE_ADDRESS 0x1003FE44
#define chest_vtable() ((u32)&WWHD_GAME_DATA(CHEST_VTABLE_ADDRESS, u8))

#define CHEST_HOME_X_OFFSET       0x2ECu
#define CHEST_HOME_Y_OFFSET       0x2F0u
#define CHEST_HOME_Z_OFFSET       0x2F4u
#define CHEST_HOME_ROT_Z_OFFSET   0x2FCu
#define CHEST_HOME_ROOM_OFFSET    0x2FEu
#define CHEST_PARAMETERS_OFFSET   0x0B0u
#define CHEST_VTABLE_OFFSET       0x0B4u
#define CHEST_PROCESS_ID_OFFSET   0x004u

#define INVALID_REWARD_ID 0xFFu

static u32 read_u32(const void* address)
{
    return *(const volatile u32*)address;
}

static u16 read_u16(const void* address)
{
    return *(const volatile u16*)address;
}

void chest_tracker_on_open(void* chest)
{
    volatile u8* base;
    u32 vtable;
    u32 parameters;
    u16 home_rotation_z;
    u8 reward_id;
    u8 home_room;

    if (chest == 0)
        return;

    base = (volatile u8*)chest;

    vtable = read_u32((const void*)(base + CHEST_VTABLE_OFFSET));

    /* Only process confirmed treasure chest actors. */
    if (vtable != chest_vtable())
        return;

    parameters = read_u32((const void*)(base + CHEST_PARAMETERS_OFFSET));

    home_rotation_z = read_u16((const void*)(base + CHEST_HOME_ROT_Z_OFFSET));
    reward_id = (u8)(home_rotation_z >> 8);
    home_room = *(volatile u8*)(base + CHEST_HOME_ROOM_OFFSET);

    if (reward_id == INVALID_REWARD_ID)
        wwhd_log("[chest] Chest reward ID is invalid");

    collected_note_chest(parameters, reward_id, (signed char)home_room);
}

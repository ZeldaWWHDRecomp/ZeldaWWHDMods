#include "byte_rules.h"
#include "atlog.h"

/*
 * Checks that set no event bit and show only as a change of a save byte. Each rule names the stage the change happens in, because the same
 * byte changes elsewhere for other reasons. They run whether or not "Log save flag changes" is on.
 *
 * Maggie Delivery Reward: Moblin's Letter (item 0x9B) is in the Delivery Bag (save bytes 0x86 to 0x8D) until it is handed to Maggie, and handing
 * it over in her house (stage Orichh) empties the slot (0x9B -> 0xFF); that is the only way it leaves the bag.
 *
 * Lenzo Bring Forest Firefly: handing the firefly over empties a bottle in his house (stage Ocmera): a bottle slot (save bytes 0x4A
 * to 0x4D) goes 0x58 (Forest Firefly) -> 0x50 (empty bottle); bottling it in the Forbidden Woods was the opposite change in stage Omori.
 * He only takes it once his picture counter (event register 0xC407, the low three bits of event byte 196) is 6 or more, so that is required too:
 * it keeps a firefly poured out earlier from counting.
 */

#define BYTE_RULES_BOTTLE_FIRST 0x4A
#define BYTE_RULES_BOTTLES 4
#define BYTE_RULES_FIREFLY 0x58
#define BYTE_RULES_EMPTY 0x50
#define BYTE_RULES_BAG_FIRST 0x86
#define BYTE_RULES_BAG_SLOTS 8
#define BYTE_RULES_MOBLIN_LETTER 0x9B
#define BYTE_RULES_LENZO_COUNTER_BYTE 196
#define BYTE_RULES_LENZO_DONE 6

static unsigned char rules_bottles[BYTE_RULES_BOTTLES];
static char rules_stage[9];
static bool rules_moblin_letter;
static bool rules_have_baseline;

static bool bag_has(const unsigned char* player, unsigned int item) {
    unsigned int i;

    for (i = 0; i < BYTE_RULES_BAG_SLOTS; i++) {
        if (player[BYTE_RULES_BAG_FIRST + i] == item) {
            return true;
        }
    }
    return false;
}

void byte_rules_update(void) {
    unsigned char player[FLAGS_PLAYER_BYTES];
    unsigned char events[FLAGS_EVENT_BYTES];
    TrackerFlags flags;
    unsigned int i;
    bool same_stage = rules_have_baseline;

    if (!read_player_region(player) || !read_event_flags(events) || !read_stage_flags(&flags)) {
        rules_have_baseline = false;
        return;
    }
    for (i = 0; i < 9; i++) {
        if (rules_stage[i] != flags.stage[i]) {
            same_stage = false;
        }
        rules_stage[i] = flags.stage[i];
    }
    if (same_stage && same_text(flags.stage, "Orichh") && rules_moblin_letter && !bag_has(player, BYTE_RULES_MOBLIN_LETTER)) {
        collected_note_named("Windfall Island - Maggie Delivery Reward");
    }
    if (same_stage && same_text(flags.stage, "Ocmera") && (events[BYTE_RULES_LENZO_COUNTER_BYTE] & 7) >= BYTE_RULES_LENZO_DONE) {
        for (i = 0; i < BYTE_RULES_BOTTLES; i++) {
            if (rules_bottles[i] == BYTE_RULES_FIREFLY && player[BYTE_RULES_BOTTLE_FIRST + i] == BYTE_RULES_EMPTY) {
                collected_note_named("Windfall Island - Lenzo Bring Forest Firefly");
            }
        }
    }
    for (i = 0; i < BYTE_RULES_BOTTLES; i++) {
        rules_bottles[i] = player[BYTE_RULES_BOTTLE_FIRST + i];
    }
    rules_moblin_letter = bag_has(player, BYTE_RULES_MOBLIN_LETTER);
    rules_have_baseline = true;
}

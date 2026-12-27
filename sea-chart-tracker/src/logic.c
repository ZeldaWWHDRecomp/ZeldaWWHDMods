#include "logic.h"

/*
 * Evaluates the randomizer's logic (generated into logic_data.h) against a set of held items.
 *
 * The world is a graph of areas. An area is reachable when an exit from a reachable area has its requirement
 * met; an event becomes true when its area is reachable and its requirement is met; a location is a check you
 * can do when its area is reachable and its requirement is met. Requirements only ever need *more*, never
 * "not", so repeating until nothing changes finds everything reachable.
 *
 * Each requirement is a postfix program: lg_code[offset...] ending in 0xFFFF. Offset 0 is "always true".
 */

#define OP_TRUE 0
#define OP_FALSE 1
#define OP_ITEM 2
#define OP_AREA 3
#define OP_EVENT 4
#define OP_AND 5
#define OP_OR 6
#define OP_END 0xFFFF
#define STACK_DEPTH 64

static unsigned char area_ok[LG_AREAS];
static unsigned char event_ok[LG_EVENTS + 1];

static int evaluate_requirement(unsigned int offset, const short* have) {
    unsigned char stack[STACK_DEPTH];
    unsigned int sp = 0;
    unsigned int pc;

    if (offset == 0) {
        return 1;
    }

    for (pc = offset; lg_code[pc] != OP_END; pc++) {
        switch (lg_code[pc]) {
            case OP_TRUE:
                stack[sp++] = 1;
                break;
            case OP_FALSE:
                stack[sp++] = 0;
                break;
            case OP_ITEM:
                stack[sp++] = have[lg_code[pc + 1]] >= (short)lg_code[pc + 2];
                pc += 2;
                break;
            case OP_AREA:
                stack[sp++] = area_ok[lg_code[pc + 1]];
                pc += 1;
                break;
            case OP_EVENT:
                stack[sp++] = event_ok[lg_code[pc + 1]];
                pc += 1;
                break;
            case OP_AND:
                sp--;
                stack[sp - 1] = stack[sp - 1] && stack[sp];
                break;
            case OP_OR:
                sp--;
                stack[sp - 1] = stack[sp - 1] || stack[sp];
                break;
            default:
                return 0;
        }
        if (sp >= STACK_DEPTH) {
            return 0;
        }
    }

    return sp == 1 ? stack[0] : 0;
}

/* Marks every area and event reachable with these items. */
static void flood_reachable_areas(const short* have) {
    unsigned int i;
    int changed;

    for (i = 0; i < LG_AREAS; i++) {
        area_ok[i] = 0;
    }
    for (i = 0; i <= LG_EVENTS; i++) {
        event_ok[i] = 0;
    }
    area_ok[LG_START_AREA] = 1;

    do {
        changed = 0;

        for (i = 0; i < LG_AREAS; i++) {
            unsigned int e;

            if (!area_ok[i]) {
                continue;
            }
            for (e = lg_exit_first[i]; e < lg_exit_first[i + 1]; e++) {
                if (!area_ok[lg_exit_to[e]] && evaluate_requirement(lg_exit_req[e], have)) {
                    area_ok[lg_exit_to[e]] = 1;
                    changed = 1;
                }
            }
        }

        for (i = 0; i < LG_EVENT_PROGRAMS; i++) {
            if (!event_ok[lg_event_id[i]] &&
                area_ok[lg_event_area[i]] &&
                evaluate_requirement(lg_event_req[i], have)) {
                event_ok[lg_event_id[i]] = 1;
                changed = 1;
            }
        }
    } while (changed);
}

static void mark_location_states(const short* have, unsigned char* state, unsigned char value) {
    unsigned int i;

    for (i = 0; i < LG_LOC_ENTRIES; i++) {
        unsigned int loc = lg_entry_loc[i];

        if (state[loc] < value &&
            area_ok[lg_entry_area[i]] &&
            evaluate_requirement(lg_entry_req[i], have)) {
            state[loc] = value;
        }
    }
}

void logic_evaluate(const short* have_sure, const short* have_most, unsigned char* state) {
    unsigned int i;

    for (i = 0; i < LG_LOCS; i++) {
        state[i] = CHECK_UNAVAILABLE;
    }

    /* What the player could hold at most: a superset of the sure items, so evaluate_requirement it first and let the
     * sure pass raise its locations to CHECK_AVAILABLE. */
    flood_reachable_areas(have_most);
    mark_location_states(have_most, state, CHECK_POSSIBLE);

    flood_reachable_areas(have_sure);
    mark_location_states(have_sure, state, CHECK_AVAILABLE);
}

const char* logic_location_name(unsigned int l) {
    return l < LG_LOCS ? lg_strings + lg_loc_name[l] : "";
}

const char* logic_region_name(unsigned int r) {
    return r < LG_REGIONS ? lg_strings + lg_region_name[r] : "";
}

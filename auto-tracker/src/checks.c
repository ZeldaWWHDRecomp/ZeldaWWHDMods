#include "checks.h"
#include "items.h"
#include "collected.h"
#include "atlog.h"
#include "wwhd_guest.h"

static short sure_items[LG_ITEMS];
static short most_items[LG_ITEMS];
static short last_sure[LG_ITEMS];
static short last_most[LG_ITEMS];
static unsigned char check_state[LG_LOCS];


static unsigned short region_total[LG_REGIONS];
static unsigned short region_available[LG_REGIONS];
static unsigned short region_possible[LG_REGIONS];
static unsigned int total_count, available_count, possible_count;

static unsigned int scope_mask = LG_PRESET_STANDARD;
static unsigned long long scope_revision;
static unsigned long long reset_revision;
static bool loaded;
static bool evaluated;
static unsigned int revision;
static unsigned int last_collected;

int checks_item(unsigned int i) {
    return loaded && i < LG_ITEMS ? sure_items[i] : 0;
}

/* The option's choices: Standard seed, Beginner seed, Everything, All locations. */
static unsigned int read_scope_option(void) {
    char choice[24];

    choice[0] = '\0';
    wwhd_config_string("scope", choice, sizeof choice);

    switch (choice[0]) {
        case 'B':
            return LG_PRESET_BEGINNER;
        case 'E':
            return LG_PRESET_EVERYTHING;
        case 'A':
            return LG_PRESET_ALL;
        default:
            return LG_PRESET_STANDARD;
    }
}

bool checks_in_scope(unsigned int l) {
    return l < LG_LOCS && (lg_loc_cats[l] & ~scope_mask) == 0;
}

static void count_check_states(void) {
    unsigned int l, r;

    total_count = available_count = possible_count = 0;
    for (r = 0; r < LG_REGIONS; r++) {
        region_total[r] = region_available[r] = region_possible[r] = 0;
    }

    for (l = 0; l < LG_LOCS; l++) {
        if (!checks_in_scope(l)) {
            continue;
        }
        r = lg_loc_region[l];
        total_count++; /* the total stays the same when a check is done; only available and possible go down */
        region_total[r]++;
        if (collected_is(l)) {
            continue; /* done: it leaves the list and the available count */
        }
        if (check_state[l] == CHECK_AVAILABLE) {
            available_count++;
            region_available[r]++;
        } else if (check_state[l] == CHECK_POSSIBLE) {
            possible_count++;
            region_possible[r]++;
        }
    }
}

void checks_update(void) {
    unsigned int i;
    bool changed = !evaluated;
    unsigned long long rev = wwhd_config_changed("scope");
    unsigned long long reset_rev = wwhd_config_changed("reset");

    if (reset_rev != reset_revision) {
        reset_revision = reset_rev;
        if (wwhd_config_bool("reset", 0)) {
            autotracker_log("checks", "option 'Reset collected checks' switched on");
            collected_reset();
            changed = true;
        }
    }
    if (collected_update()) {
        changed = true;
    }

    if (!read_items_from_save(sure_items, most_items)) {
        if (loaded) {
            loaded = false;
            revision++;
        }
        evaluated = false;
        return;
    }
    loaded = true;

    /* A brand new file has nothing collected, whatever an earlier file left behind. */
    if (collected_count() > 0 && sure_items[LG_HEARTS] <= 3) {
        unsigned int held = 0;

        for (i = 0; i < LG_TRACKED; i++) {
            held += (unsigned int)(i != LG_HEARTS && sure_items[i] > 0);
        }
        if (held == 0) {
            autotracker_log("checks", "new save file detected (no items, 3 hearts): collected checks cleared");
            collected_reset();
            changed = true;
        }
    }

    if (rev != scope_revision) {
        scope_revision = rev;
        scope_mask = read_scope_option();
        changed = true;
    }

    if (collected_count() != last_collected) {
        last_collected = collected_count();
        changed = true;  /* a chest or salvage hook marked a check: recount */
    }

    for (i = 0; i < LG_ITEMS && !changed; i++) {
        changed = sure_items[i] != last_sure[i] || most_items[i] != last_most[i];
    }

    if (!changed) {
        return;
    }

    for (i = 0; i < LG_ITEMS; i++) {
        last_sure[i] = sure_items[i];
        last_most[i] = most_items[i];
    }

    logic_evaluate(sure_items, most_items, check_state);
    count_check_states();
    evaluated = true;
    revision++;

    autotracker_log_int("checks", "available: ", (int)available_count);
    autotracker_log_int("checks", "possible: ", (int)possible_count);
    autotracker_log_int("checks", "collected (hidden): ", (int)collected_count());
    autotracker_log_int("checks", "checks in scope (the total, collected ones included): ", (int)total_count);
}

bool checks_loaded(void) {
    return loaded && evaluated;
}

unsigned int checks_state(unsigned int l) {
    return checks_in_scope(l) && !collected_is(l) ? check_state[l] : CHECK_UNAVAILABLE;
}

unsigned int checks_total(void) { return total_count; }
unsigned int checks_available(void) { return available_count; }
unsigned int checks_possible(void) { return possible_count; }

unsigned int checks_region_total(unsigned int r) { return r < LG_REGIONS ? region_total[r] : 0; }
unsigned int checks_region_available(unsigned int r) { return r < LG_REGIONS ? region_available[r] : 0; }
unsigned int checks_region_possible(unsigned int r) { return r < LG_REGIONS ? region_possible[r] : 0; }

unsigned int checks_revision(void) {
    return revision;
}

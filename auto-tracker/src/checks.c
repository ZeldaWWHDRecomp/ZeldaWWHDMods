#include "checks.h"
#include "items.h"
#include "collected.h"
#include "atlog.h"
#include "permalink.h"
#include "wwhd_guest.h"

static short sure_items[LG_ITEMS];
static short most_items[LG_ITEMS];
static short last_sure[LG_ITEMS];
static short last_most[LG_ITEMS];
static unsigned char check_state[LG_LOCS];


static unsigned short region_total[LG_REGIONS];
static unsigned short region_available[LG_REGIONS];
static unsigned int total_count, available_count, done_count;

static unsigned int scope_mask = LG_PRESET_STANDARD;
static Permalink seed;
static bool have_seed;
static unsigned char seed_excluded[LG_LOCS];
static char seed_text[400];
static unsigned int seed_poll;
static unsigned long long reset_revision;
static bool loaded;
static bool evaluated;
static unsigned int revision;
static unsigned int last_collected;

int checks_item(unsigned int i) {
    return loaded && i < LG_ITEMS ? sure_items[i] : 0;
}

const Permalink* seed_settings(void) {
    return have_seed ? &seed : 0;
}

/* The permalink text: the game's own (port setting randomizer.permalink, empty on a port without it or a game that is
 * not randomized), else what the player typed in the mod's options. */
static void read_permalink_text(char* text, unsigned int cap) {
    text[0] = '\0';
    if (wwhd_setting_get("randomizer.permalink", WWHD_SETTING_STRING, text, cap) < 2) {
        text[0] = '\0';
        wwhd_config_string("permalink", text, cap);
    }
}

/* Follows the permalink: true when the seed it names changed (or went away). */
static bool seed_update(void) {
    static char text[sizeof seed_text];
    static bool first = true;
    Permalink p;
    unsigned int l;

    if (!first && ++seed_poll % 30 != 0) {
        return false;
    }
    read_permalink_text(text, sizeof text);
    if (!first && pl_strcmp(text, seed_text) == 0) {
        return false;
    }
    first = false;
    pl_strcpy(seed_text, text);

    if (text[0] && permalink_parse(text, &p)) {
        seed = p;
        have_seed = true;
        for (l = 0; l < LG_LOCS; l++) {
            seed_excluded[l] = permalink_excluded(&seed, l);
        }
        autotracker_log("seed", "permalink read: seed and settings follow the permalink");
        autotracker_log("seed", seed.seed);
        autotracker_log("seed", seed.version);
        autotracker_log_int("seed", "excluded locations: ", (int)seed.excluded_count);
        autotracker_log_int("seed", "categories mask: ", (int)seed.categories);
        if (seed.dungeons_race_mode) {
            autotracker_log("seed", "Progress Dungeons is race mode: every dungeon is counted, not only the required ones");
        }
    } else {
        if (text[0]) {
            autotracker_log("seed", "the permalink could not be read (wrong randomizer version or not a permalink)");
        }
        have_seed = false;
        memset(seed_excluded, 0, sizeof seed_excluded);
    }
    return true;
}

bool checks_in_scope(unsigned int l) {
    return l < LG_LOCS && (lg_loc_cats[l] & ~scope_mask) == 0 && !seed_excluded[l];
}

static void count_check_states(void) {
    unsigned int l, r;

    total_count = available_count = done_count = 0;
    for (r = 0; r < LG_REGIONS; r++) {
        region_total[r] = region_available[r] = 0;
    }

    for (l = 0; l < LG_LOCS; l++) {
        if (!checks_in_scope(l)) {
            continue;
        }
        r = lg_loc_region[l];
        total_count++; /* the total stays the same when a check is done; only the available count goes down */
        region_total[r]++;
        if (collected_is(l)) {
            done_count++;
            continue; /* done: it leaves the list and the available count */
        }
        if (check_state[l] == CHECK_AVAILABLE) {
            available_count++;
            region_available[r]++;
        }
    }
}

void checks_update(void) {
    unsigned int i;
    bool changed = !evaluated;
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

    if (seed_update()) {
        scope_mask = have_seed ? seed.categories : LG_PRESET_STANDARD;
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
    autotracker_log_int("checks", "collected (hidden): ", (int)collected_count());
    autotracker_log_int("checks", "checks in scope (the total, collected ones included): ", (int)total_count);
}

bool checks_loaded(void) {
    return loaded && evaluated;
}

unsigned int checks_state(unsigned int l) {
    /* A check is available or it is not: the engine's "possible" (items the save cannot show) counts as not available. */
    return checks_in_scope(l) && !collected_is(l) && check_state[l] == CHECK_AVAILABLE ? CHECK_AVAILABLE : CHECK_UNAVAILABLE;
}

unsigned int checks_total(void) { return total_count; }
unsigned int checks_available(void) { return available_count; }
unsigned int checks_done(void) { return done_count; }

unsigned int checks_region_total(unsigned int r) { return r < LG_REGIONS ? region_total[r] : 0; }
unsigned int checks_region_available(unsigned int r) { return r < LG_REGIONS ? region_available[r] : 0; }

unsigned int checks_revision(void) {
    return revision;
}

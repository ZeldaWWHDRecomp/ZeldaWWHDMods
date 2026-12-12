#include "wwhd_guest.h"
#include "permalink.h"
#include "logic_data.h"
#include "permalink_data.h"

/* Layout: base64( version NUL seed NUL packed-bits ). The bits are LSB first, options in pl_bits order. */

static int b64_value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

/* Decodes into out (cap bytes); returns the length, or -1 on a bad character or overflow. Spaces are skipped, a '='
 * ends the data, and anything after it is ignored. */
static int b64_decode(const char* s, unsigned char* out, unsigned int cap) {
    unsigned int n = 0, acc = 0, nbits = 0;

    for (; *s && *s != '='; s++) {
        int v;

        if (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') {
            continue;
        }
        v = b64_value(*s);
        if (v < 0) {
            return -1;
        }
        acc = (acc << 6) | (unsigned int)v;
        nbits += 6;
        if (nbits >= 8) {
            nbits -= 8;
            if (n >= cap) {
                return -1;
            }
            out[n++] = (unsigned char)((acc >> nbits) & 0xFF);
        }
    }
    return (int)n;
}

typedef struct {
    const unsigned char* data;
    unsigned int size, bit;
} Bits;

/* Reads len bits (len <= 16); -1 past the end. */
static int bits_read(Bits* b, unsigned int len) {
    int value = 0;
    unsigned int i;

    for (i = 0; i < len; i++) {
        unsigned int byte = b->bit >> 3;

        if (byte >= b->size) {
            return -1;
        }
        value |= (int)((b->data[byte] >> (b->bit & 7)) & 1u) << i;
        b->bit++;
    }
    return value;
}

static unsigned int categories_for(const int* progress) {
    static const struct {
        int option;
        unsigned int cats;
    } map[] = {
        {PL_PROGRESSGREATFAIRIES, LG_CAT_GREAT_FAIRY},
        {PL_PROGRESSPUZZLECAVES, LG_CAT_PUZZLE_SECRET_CAVE},
        {PL_PROGRESSCOMBATCAVES, LG_CAT_COMBAT_SECRET_CAVE},
        {PL_PROGRESSSHORTSIDEQUESTS, LG_CAT_SHORT_SIDE_QUEST},
        {PL_PROGRESSLONGSIDEQUESTS, LG_CAT_LONG_SIDE_QUEST},
        {PL_PROGRESSSPOILSTRADING, LG_CAT_SPOILS_TRADING},
        {PL_PROGRESSMINIGAMES, LG_CAT_MINIGAME},
        {PL_PROGRESSFREEGIFTS, LG_CAT_FREE_GIFT},
        {PL_PROGRESSMAIL, LG_CAT_MAIL},
        {PL_PROGRESSPLATFORMSRAFTS, LG_CAT_PLATFORM | LG_CAT_RAFT},
        {PL_PROGRESSSUBMARINES, LG_CAT_SUBMARINE},
        {PL_PROGRESSEYEREEFS, LG_CAT_EYE_REEF_CHESTS},
        {PL_PROGRESSOCTOSGUNBOATS, LG_CAT_BIG_OCTO | LG_CAT_GUNBOAT},
        {PL_PROGRESSTRIFORCECHARTS, LG_CAT_SUNKEN_TREASURE},
        {PL_PROGRESSTREASURECHARTS, LG_CAT_SUNKEN_TREASURE},
        {PL_PROGRESSEXPPURCHASES, LG_CAT_EXPENSIVE_PURCHASE},
        {PL_PROGRESSMISC, LG_CAT_MISC},
        {PL_PROGRESSTINGLECHESTS, LG_CAT_TINGLE_CHEST},
        {PL_PROGRESSBATTLESQUID, LG_CAT_BATTLE_SQUID},
        {PL_PROGRESSSAVAGELABYRINTH, LG_CAT_SAVAGE_LABYRINTH},
        {PL_PROGRESSISLANDPUZZLES, LG_CAT_ISLAND_PUZZLE},
        {PL_PROGRESSDUNGEONSECRETS, LG_CAT_DUNGEON_SECRET},
        {PL_PROGRESSOBSCURE, LG_CAT_OBSCURE},
    };
    unsigned int cats = LG_CAT_ALWAYS_PROGRESSION, i;

    if (progress[PL_PROGRESSDUNGEONS] > 0) {
        cats |= LG_CAT_DUNGEON;
    }
    for (i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (progress[map[i].option]) {
            cats |= map[i].cats;
        }
    }
    return cats;
}

bool permalink_parse(const char* text, Permalink* out) {
    static unsigned char raw[512];
    int n, v, p[3], parts = 0;
    unsigned int i, start[3];
    Bits b;
    int progress[PL_PROGRESSOBSCURE + 1];
    Permalink r;
    int value[PL_OPTIONS];

    memset(&r, 0, sizeof r);
    n = b64_decode(text, raw, sizeof raw);
    if (n <= 0) {
        return false;
    }
    /* version NUL seed NUL bits (the bits may hold zero bytes, so only the first two NULs split) */
    start[0] = 0;
    for (i = 0; i < (unsigned int)n && parts < 2; i++) {
        if (raw[i] == 0) {
            p[parts++] = (int)i;
            start[parts] = i + 1;
        }
    }
    if (parts < 2) {
        return false;
    }
    if ((unsigned int)p[0] >= sizeof r.version || (unsigned int)(p[1] - p[0] - 1) >= sizeof r.seed) {
        return false;
    }
    memcpy(r.version, raw, (unsigned int)p[0]);
    memcpy(r.seed, raw + start[1], (unsigned int)(p[1] - p[0] - 1));

    b.data = raw + start[2];
    b.size = (unsigned int)n - start[2];
    b.bit = 0;

    memset(value, 0, sizeof value);
    for (i = 0; i < PL_OPTIONS; i++) {
        if (i == PL_STARTINGGEAR) {
            unsigned int k;

            for (k = 0; k < PL_REGULAR_ITEMS; k++) {
                if (bits_read(&b, 1) < 0) return false;
            }
            for (k = 0; k < PL_PROGRESSIVE_ITEMS; k++) {
                if (bits_read(&b, 3) < 0) return false;
            }
        } else if (i == PL_EXCLUDEDLOCATIONS) {
            unsigned int k;

            for (k = 0; k < PL_LOCATIONS; k++) {
                v = bits_read(&b, 1);
                if (v < 0) return false;
                if (v) {
                    r.excluded[k >> 3] |= (unsigned char)(1u << (k & 7));
                    r.excluded_count++;
                }
            }
        } else {
            unsigned int w = pl_bits[i], done = 0;
            int got = 0;

            while (done < w) {  /* options up to 8 bits */
                unsigned int take = w - done > 8 ? 8 : w - done;

                v = bits_read(&b, take);
                if (v < 0) return false;
                got |= v << done;
                done += take;
            }
            value[i] = got;
        }
    }

    for (i = 0; i <= PL_PROGRESSOBSCURE; i++) {
        progress[i] = value[i];
    }
    r.categories = categories_for(progress);
    r.dungeons_race_mode = value[PL_PROGRESSDUNGEONS] == 2;
    r.remove_swords = value[PL_REMOVESWORDS] != 0;
    r.skip_refights = value[PL_SKIPREFIGHTS] != 0;
    r.open_drc = value[PL_OPENDRC] != 0;
    r.magic_always_double = value[PL_PROGRESSIVEMAGICALWAYSDOUBLE] != 0;
    *out = r;
    return true;
}

bool permalink_excluded(const Permalink* p, unsigned int logic_loc) {
    unsigned int k;
    const char* name;

    if (logic_loc >= LG_LOCS || p->excluded_count == 0) {
        return false;
    }
    name = lg_strings + lg_loc_name[logic_loc];
    for (k = 0; k < PL_LOCATIONS; k++) {
        if ((p->excluded[k >> 3] >> (k & 7)) & 1u && pl_strcmp(pl_location[k], name) == 0) {
            return true;
        }
    }
    return false;
}

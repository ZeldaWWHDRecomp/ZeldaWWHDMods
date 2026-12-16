#include "items.h"

#include "wwhd_guest.h"
#include "collected.h"
#include "keys.h"
#include "wwhd/save.h"

/*
 * Offsets are relative to the start of the save data (the save-info pointer + WWHD_OFFSET_save_info). They are the
 * ones the port's own progress page reads (runtime/src/mods/game_progress.h, checked on HD saves).
 */
#define OFF_MAX_LIFE      0x00  /* u16, quarter hearts */
#define OFF_WALLET        0x12  /* 0 = 500, 1 = 1000, 2 = 5000 rupees */
#define OFF_MAX_MAGIC     0x13  /* 0, 16 or 32 */
#define OFF_ITEMS         0x3C  /* 21 slots of one byte; 0xFF is empty */
#define OFF_GOT_ITEMS     0x51  /* per-inventory_slot_item "got" bits; the bow's hold the Fire & Ice and Light Arrows */
#define OFF_ARROW_MAX     0x6F
#define OFF_BOMB_MAX      0x70
#define OFF_COLLECT       0xB4  /* swords, shields, Power Bracelets */
#define OFF_SONGS         0xBD  /* 6 bits */
#define OFF_TRIFORCE      0xBE  /* 8 bits */
#define OFF_PEARLS        0xBF  /* 3 bits: Nayru, Din, Farore */
#define OFF_CHARTS        0xD4  /* dSv_player_map_c (0xC4) + 0x10: 128 bits, one per chart item (collect map N is bit N-1) */
#define OFF_STAGES        0x380 /* stage table, 0x24 bytes each */
#define STAGE_SIZE        0x24
#define STAGE_KEYS        0x20  /* small keys in hand (s8) */
#define STAGE_ITEMS       0x21  /* save_bit_is_set 2: Big Key */
#define OFF_STAGE_COPY    0x778 /* working copy of the stage in play */
#define OFF_STAGE_NO      0x79C /* its stage number (s8) */

#define EMPTY_SLOT 0xFF
#define UNKNOWN_MOST 99

typedef volatile const unsigned char* Save;

static unsigned int save_bit_is_set(Save d, unsigned int off, unsigned int n) {
    return (d[off] >> n) & 1u;
}

/* The charts the player holds are fully visible in the save (collect map N is the item 255 - N), so a chart the save does not
 * show is one the player does not have: it is neither sure nor possible. The sunken treasures need these. */
static void read_charts(Save d, short* sure, short* most) {
    static int last_count = -1;
    unsigned int n, count = 0;

    for (n = 1; n <= 64; n++) {
        unsigned int bit = n - 1;
        unsigned int owned = (d[OFF_CHARTS + (bit >> 5) * 4 + 3 - ((bit & 31) >> 3)] >> (bit & 7)) & 1u;
        unsigned int idx = lg_game_item[255 - n];

        if (owned) {
            count++;
        }
        if (idx < LG_ITEMS) {
            sure[idx] = (short)owned;
            most[idx] = (short)owned;
        }
    }
    if ((int)count != last_count) {
        last_count = (int)count;
        autotracker_log_int("items", "charts of every kind in the save (only treasure and triforce charts open sunken treasures): ", (int)count);
    }
}

/* Tingle statues seen as story event bits when the player receives them (selector = byte << 8 | mask). Wind 0x6A40 was
 * seen at its chest; Forbidden 0x6A08 came with Maggie's gift (0x6A01 is that gift's own bit). Goddess 0x6A10, Earth 0x6A20 and
 * Dragon 0x6A04 were seen in the player's logs. */
static void read_statues(short* sure, short* most) {
    static const struct { unsigned short item; unsigned char byte, mask; } statues[] = {
        {79, 106, 0x08},  /* Forbidden */
        {82, 106, 0x40},  /* Wind */
        {80, 106, 0x10},  /* Goddess */
        {81, 106, 0x20},  /* Earth */
        {78, 106, 0x04},  /* Dragon */
    };
    static int last_count = -1;
    unsigned char events[FLAGS_EVENT_BYTES];
    unsigned int i;
    int count = 0;

    if (!read_event_flags(events)) {
        return;
    }
    for (i = 0; i < sizeof statues / sizeof statues[0]; i++) {
        if (events[statues[i].byte] & statues[i].mask) {
            sure[statues[i].item] = 1;
            most[statues[i].item] = 1;
            count++;
        } else {
            /* The save shows every statue the player has, so one that is not there is not held (not merely possible). */
            sure[statues[i].item] = 0;
            most[statues[i].item] = 0;
        }
    }
    if (count != last_count) {
        last_count = count;
        autotracker_log_int("items", "Tingle statues found in the save's event bits (of 5): ", count);
    }
}

/* Delivery Bag (dSv mReserve, 8 slots at 0x86). Item ids 0x98 to 0x9C are the letters and the Cabana Deed. An item leaves the
 * bag once it is handed over, so every one the bag has shown is remembered (letters-<key>.bin, one bit per item, kept per save slot) and counts as held
 * from then on. An item never seen is not held: it is neither sure nor possible. */
#define OFF_DELIVERY_BAG 0x86

static void read_delivery_bag(Save d, short* sure, short* most) {
    static unsigned char seen;
    static unsigned int seen_key, seen_serial;
    unsigned int key = collected_slot_file_key();
    char name[24];
    unsigned char before;
    unsigned int n;

    if (key != seen_key) { /* another save slot: its own letters */
        unsigned char b = 0;

        seen_key = key;
        seen = 0;
        collected_file_name(name, "letters-", key);
        if (key != 0 && wwhd_file_read(name, &b, 1) == 1) {
            seen = b;
        }
    }
    if (seen_serial != collected_new_file_serial()) { /* a new save file was started in this slot: no letters yet */
        seen_serial = collected_new_file_serial();
        seen = 0;
        if (key != 0) {
            unsigned char zero = 0;

            collected_file_name(name, "letters-", key);
            wwhd_file_write(name, &zero, 1);
        }
    }
    before = seen;
    for (n = 0; n < 8; n++) {
        unsigned int id = d[OFF_DELIVERY_BAG + n];

        if (id >= 0x98 && id <= 0x9C) {
            seen |= (unsigned char)(1u << (id - 0x98));
        }
    }
    if (seen != before && key != 0) {
        collected_file_name(name, "letters-", key);
        wwhd_file_write(name, &seen, 1);
        autotracker_log_int("items", "delivery items seen in the bag (bit mask, saved): ", seen);
    }
    for (n = 0; n < 5; n++) {
        unsigned int idx = lg_game_item[0x98 + n];

        if (idx < LG_ITEMS) {
            sure[idx] = (short)((seen >> n) & 1u);
            most[idx] = sure[idx];
        }
    }
}

/* Blue Chu Jelly (item 0x4B) is counted in the bag's quantity table: byte 0xA2 went 0x54 to 0x55 on picking one up and 0x63 to
 * 0x54 when the Potion Shop took 15. Held while the count is above zero; the only check that needs it is the Potion Shop's. */
#define OFF_BLUE_CHU_COUNT 0xA2

static void read_blue_chu_jelly(Save d, short* sure, short* most) {
    unsigned int idx = lg_game_item[0x4B];

    if (idx < LG_ITEMS) {
        sure[idx] = d[OFF_BLUE_CHU_COUNT] > 0;
        most[idx] = sure[idx];
    }
}

static unsigned int inventory_slot_item(Save d, unsigned int n) {
    return d[OFF_ITEMS + n];
}

/* Small keys the player has found in a dungeon's stage entry: the keys in hand plus the key doors already opened (a
 * used key leaves the save). While the player is inside the dungeon, the working copy is the live one. */
static int small_key_count(Save d, int stage) {
    unsigned int rec = OFF_STAGES + stage * STAGE_SIZE;
    int value;

    if ((signed char)d[OFF_STAGE_NO] == stage) {
        rec = OFF_STAGE_COPY;
    }
    value = (signed char)d[rec + STAGE_KEYS];
    if (value < 0) {
        value = 0;
    }
    return value + keys_opened_doors(stage - 3, d + rec + 4);
}

static int big_key_count(Save d, int stage) {
    unsigned int v = d[OFF_STAGES + stage * STAGE_SIZE + STAGE_ITEMS];

    if ((signed char)d[OFF_STAGE_NO] == stage) {
        v |= d[OFF_STAGE_COPY + STAGE_ITEMS];
    }
    return (v >> 2) & 1u;
}

/* The seed's settings the logic depends on and the game does not tell a mod come from the permalink (see checks.c);
 * without one the randomizer's defaults apply: closed Dragon Roost Cavern, rematch bosses, swords.
 *
 * Magic always double needs nothing: the logic only asks for it when the player holds one magic meter, and with it
 * the first meter already makes the save's maximum magic 32, which the tracker counts as two. Swordless mode never
 * gives Link a sword, so once the save holds one the seed is not swordless, whatever the permalink says; with no
 * sword yet the permalink decides (a seed can also start without one and place it later). */
static void read_setting_options(short* sure) {
    const Permalink* seed = seed_settings();
    int swordless = seed && seed->remove_swords && sure[LG_PROGRESSIVE_SWORD] == 0;

    sure[LG_OPEN_DRC] = (short)(seed && seed->open_drc);
    sure[LG_SKIP_REFIGHTS] = (short)(seed && seed->skip_refights);
    sure[LG_REMOVE_SWORDS] = (short)swordless;
    sure[LG_REMOVE_SWORDS_OFF] = (short)!swordless;
    sure[LG_PROGRESSIVE_MAGIC_ALWAYS_DOUBLE] = 0;
}

bool read_items_from_save(short* sure, short* most) {
    unsigned int base = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    unsigned int max_life;
    unsigned int i, sword, shield, bow, bow_got, sail, picto, bombs, arrows, magic;
    Save d;

    if (base == 0) {
        return false;
    }

    max_life = dComIfGs_player_status_a.max_life;
    if (max_life < 12 || max_life > 80) {
        return false; /* no save file loaded */
    }

    d = (Save)(base + WWHD_OFFSET_save_info);

    for (i = 0; i < LG_ITEMS; i++) {
        sure[i] = 0;
        most[i] = i < LG_TRACKED ? 0 : UNKNOWN_MOST;
    }

    sure[LG_HEARTS] = (short)(max_life / 4);

    /* Progressive items: how far along each chain the player is. */
    sword = save_bit_is_set(d, OFF_COLLECT, 3) ? 4 : save_bit_is_set(d, OFF_COLLECT, 2) ? 3 : save_bit_is_set(d, OFF_COLLECT, 1) ? 2 : save_bit_is_set(d, OFF_COLLECT, 0);
    shield = save_bit_is_set(d, OFF_COLLECT + 1, 1) ? 2 : save_bit_is_set(d, OFF_COLLECT + 1, 0);

    bow = inventory_slot_item(d, 12);
    bow_got = d[OFF_GOT_ITEMS + 12];
    if (bow == EMPTY_SLOT) {
        sure[LG_PROGRESSIVE_BOW] = 0;
    } else if ((bow_got & 4) || bow == 0x36) {
        sure[LG_PROGRESSIVE_BOW] = 3;
    } else if ((bow_got & 2) || bow >= 0x35) {
        sure[LG_PROGRESSIVE_BOW] = 2;
    } else {
        sure[LG_PROGRESSIVE_BOW] = 1;
    }

    sail = inventory_slot_item(d, 1);
    sure[LG_PROGRESSIVE_SAIL] = sail == 0x77 ? 2 : (sail == EMPTY_SLOT ? 0 : 1);

    picto = inventory_slot_item(d, 8);
    sure[LG_PROGRESSIVE_PICTO_BOX] = picto == 0x26 ? 2 : (picto == EMPTY_SLOT ? 0 : 1);

    bombs = d[OFF_BOMB_MAX];
    arrows = d[OFF_ARROW_MAX];
    magic = d[OFF_MAX_MAGIC];

    sure[LG_PROGRESSIVE_SWORD] = (short)sword;
    sure[LG_PROGRESSIVE_SHIELD] = (short)shield;
    sure[LG_PROGRESSIVE_WALLET] = d[OFF_WALLET] > 2 ? 2 : d[OFF_WALLET];
    sure[LG_PROGRESSIVE_BOMB_BAG] = bombs >= 99 ? 2 : (bombs >= 60 ? 1 : 0);
    sure[LG_PROGRESSIVE_QUIVER] = arrows >= 99 ? 2 : (arrows >= 60 ? 1 : 0);
    sure[LG_PROGRESSIVE_MAGIC_METER] = magic >= 32 ? 2 : (magic > 0 ? 1 : 0);

    /* Items that sit in one inventory inventory_slot_item under their own ID. */
    sure[LG_WIND_WAKER]     = inventory_slot_item(d, 2) == 0x22;
    sure[LG_GRAPPLING_HOOK] = inventory_slot_item(d, 3) == 0x25;
    sure[LG_SPOILS_BAG]     = inventory_slot_item(d, 4) == 0x24;
    sure[LG_BOOMERANG]      = inventory_slot_item(d, 5) == 0x2D;
    sure[LG_DEKU_LEAF]      = inventory_slot_item(d, 6) == 0x34;
    sure[LG_IRON_BOOTS]     = inventory_slot_item(d, 9) == 0x29;
    sure[LG_MAGIC_ARMOR]    = inventory_slot_item(d, 10) == 0x2A;
    sure[LG_BAIT_BAG]       = inventory_slot_item(d, 11) == 0x2C;
    sure[LG_BOMBS]          = inventory_slot_item(d, 13) == 0x31;
    sure[LG_DELIVERY_BAG]   = inventory_slot_item(d, 18) == 0x30;
    sure[LG_HOOKSHOT]       = inventory_slot_item(d, 19) == 0x2F;
    sure[LG_SKULL_HAMMER]   = inventory_slot_item(d, 20) == 0x33;
    sure[LG_POWER_BRACELETS] = (short)save_bit_is_set(d, OFF_COLLECT + 2, 0);

    /* Any of the four bottle slots. */
    for (i = 14; i < 18; i++) {
        if (inventory_slot_item(d, i) != EMPTY_SLOT) {
            sure[LG_EMPTY_BOTTLE] = 1;
        }
    }

    /* Songs: Wind's Requiem, Ballad of Gales, Command Melody, Earth God's Lyric, Wind God's Aria, Song of Passing. */
    sure[LG_WINDS_REQUIEM]    = (short)save_bit_is_set(d, OFF_SONGS, 0);
    sure[LG_BALLAD_OF_GALES]  = (short)save_bit_is_set(d, OFF_SONGS, 1);
    sure[LG_COMMAND_MELODY]   = (short)save_bit_is_set(d, OFF_SONGS, 2);
    sure[LG_EARTH_GODS_LYRIC] = (short)save_bit_is_set(d, OFF_SONGS, 3);
    sure[LG_WIND_GODS_ARIA]   = (short)save_bit_is_set(d, OFF_SONGS, 4);
    sure[LG_SONG_OF_PASSING]  = (short)save_bit_is_set(d, OFF_SONGS, 5);

    sure[LG_NAYRUS_PEARL]  = (short)save_bit_is_set(d, OFF_PEARLS, 0);
    sure[LG_DINS_PEARL]    = (short)save_bit_is_set(d, OFF_PEARLS, 1);
    sure[LG_FARORES_PEARL] = (short)save_bit_is_set(d, OFF_PEARLS, 2);

    for (i = 0; i < 8; i++) {
        sure[LG_TRIFORCE_SHARD_1 + i] = (short)save_bit_is_set(d, OFF_TRIFORCE, i);
    }

    /* Dungeon keys. Stage entries: 3 Dragon Roost, 4 Forbidden Woods, 5 Tower of the Gods, 6 Earth, 7 Wind. */
    sure[LG_DRAGON_ROOST_CAVERN_SMALL_KEY] = (short)small_key_count(d, 3);
    sure[LG_DRAGON_ROOST_CAVERN_BIG_KEY]   = (short)big_key_count(d, 3);
    sure[LG_FORBIDDEN_WOODS_SMALL_KEY]     = (short)small_key_count(d, 4);
    sure[LG_FORBIDDEN_WOODS_BIG_KEY]       = (short)big_key_count(d, 4);
    sure[LG_TOWER_OF_THE_GODS_SMALL_KEY]   = (short)small_key_count(d, 5);
    sure[LG_TOWER_OF_THE_GODS_BIG_KEY]     = (short)big_key_count(d, 5);
    sure[LG_EARTH_TEMPLE_SMALL_KEY]        = (short)small_key_count(d, 6);
    sure[LG_EARTH_TEMPLE_BIG_KEY]          = (short)big_key_count(d, 6);
    sure[LG_WIND_TEMPLE_SMALL_KEY]         = (short)small_key_count(d, 7);
    sure[LG_WIND_TEMPLE_BIG_KEY]           = (short)big_key_count(d, 7);

    read_setting_options(sure);

    /* The most the player could hold: what the save shows, small keys already count the doors they opened. */
    for (i = 0; i < LG_TRACKED; i++) {
        most[i] = sure[i];
    }

    read_charts(d, sure, most);
    read_statues(sure, most);
    read_delivery_bag(d, sure, most);
    read_blue_chu_jelly(d, sure, most);

    /* Statues, letters and keys found in chests the player has opened (and charts, which the save already showed). */
    collected_apply_items(sure, most);

    return true;
}

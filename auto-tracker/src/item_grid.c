#include "checks.h"
#include "wwhd_guest.h"

/*
 * The item tracker: a grid of small labelled cells, one per item the randomizer logic cares about. A cell is
 * bright while the save proves you hold the item and dim otherwise; progressive items and counted items show
 * their level or count after the label. Drawn as text cells until the game's own item icons can be named.
 */

#define GRID_COLUMNS 7
#define CELL_W 66.0f
#define CELL_H 30.0f
#define CELL_GAP 3.0f
#define CELL_TEXT 18.0f

enum { CELL_FLAG, CELL_LEVEL, CELL_COUNT, CELL_SHARDS };

typedef struct {
    const char* label;
    unsigned short item;
    unsigned char kind;
    unsigned int color;
} grid_cell;

#define C_GEAR 0xFFE080FFu
#define C_TOOL 0x90E0FFFFu
#define C_SONG 0xA0FFB0FFu
#define C_QUEST 0xFFA0E0FFu
#define C_KEY 0xFFFFFFFFu

static const grid_cell grid_cells[] = {
    {"Sword", LG_PROGRESSIVE_SWORD, CELL_LEVEL, C_GEAR},
    {"Shield", LG_PROGRESSIVE_SHIELD, CELL_LEVEL, C_GEAR},
    {"Bow", LG_PROGRESSIVE_BOW, CELL_LEVEL, C_GEAR},
    {"Bombs", LG_BOMBS, CELL_FLAG, C_GEAR},
    {"BmbBag", LG_PROGRESSIVE_BOMB_BAG, CELL_LEVEL, C_GEAR},
    {"Quiver", LG_PROGRESSIVE_QUIVER, CELL_LEVEL, C_GEAR},
    {"Wallet", LG_PROGRESSIVE_WALLET, CELL_LEVEL, C_GEAR},

    {"Boomer", LG_BOOMERANG, CELL_FLAG, C_TOOL},
    {"Hookst", LG_HOOKSHOT, CELL_FLAG, C_TOOL},
    {"Grapple", LG_GRAPPLING_HOOK, CELL_FLAG, C_TOOL},
    {"Leaf", LG_DEKU_LEAF, CELL_FLAG, C_TOOL},
    {"IronB", LG_IRON_BOOTS, CELL_FLAG, C_TOOL},
    {"Hammer", LG_SKULL_HAMMER, CELL_FLAG, C_TOOL},
    {"Brclts", LG_POWER_BRACELETS, CELL_FLAG, C_TOOL},

    {"MagArm", LG_MAGIC_ARMOR, CELL_FLAG, C_TOOL},
    {"Picto", LG_PROGRESSIVE_PICTO_BOX, CELL_LEVEL, C_TOOL},
    {"Bait", LG_BAIT_BAG, CELL_FLAG, C_TOOL},
    {"Spoils", LG_SPOILS_BAG, CELL_FLAG, C_TOOL},
    {"Deliv", LG_DELIVERY_BAG, CELL_FLAG, C_TOOL},
    {"Bottle", LG_EMPTY_BOTTLE, CELL_COUNT, C_TOOL},
    {"Sail", LG_PROGRESSIVE_SAIL, CELL_LEVEL, C_TOOL},

    {"WWaker", LG_WIND_WAKER, CELL_FLAG, C_SONG},
    {"Requiem", LG_WINDS_REQUIEM, CELL_FLAG, C_SONG},
    {"Ballad", LG_BALLAD_OF_GALES, CELL_FLAG, C_SONG},
    {"Command", LG_COMMAND_MELODY, CELL_FLAG, C_SONG},
    {"Earth", LG_EARTH_GODS_LYRIC, CELL_FLAG, C_SONG},
    {"Wind", LG_WIND_GODS_ARIA, CELL_FLAG, C_SONG},
    {"Passing", LG_SONG_OF_PASSING, CELL_FLAG, C_SONG},

    {"Din", LG_DINS_PEARL, CELL_FLAG, C_QUEST},
    {"Farore", LG_FARORES_PEARL, CELL_FLAG, C_QUEST},
    {"Nayru", LG_NAYRUS_PEARL, CELL_FLAG, C_QUEST},
    {"Magic", LG_PROGRESSIVE_MAGIC_METER, CELL_LEVEL, C_QUEST},
    {"Hearts", LG_HEARTS, CELL_COUNT, C_QUEST},
    {"Triforce", LG_TRIFORCE_SHARD_1, CELL_SHARDS, C_QUEST},
    {"", 0, CELL_FLAG, 0},

    {"DRC key", LG_DRAGON_ROOST_CAVERN_SMALL_KEY, CELL_COUNT, C_KEY},
    {"FW key", LG_FORBIDDEN_WOODS_SMALL_KEY, CELL_COUNT, C_KEY},
    {"ToG key", LG_TOWER_OF_THE_GODS_SMALL_KEY, CELL_COUNT, C_KEY},
    {"ET key", LG_EARTH_TEMPLE_SMALL_KEY, CELL_COUNT, C_KEY},
    {"WT key", LG_WIND_TEMPLE_SMALL_KEY, CELL_COUNT, C_KEY},
    {"", 0, CELL_FLAG, 0},
    {"", 0, CELL_FLAG, 0},

    {"DRC big", LG_DRAGON_ROOST_CAVERN_BIG_KEY, CELL_FLAG, C_KEY},
    {"FW big", LG_FORBIDDEN_WOODS_BIG_KEY, CELL_FLAG, C_KEY},
    {"ToG big", LG_TOWER_OF_THE_GODS_BIG_KEY, CELL_FLAG, C_KEY},
    {"ET big", LG_EARTH_TEMPLE_BIG_KEY, CELL_FLAG, C_KEY},
    {"WT big", LG_WIND_TEMPLE_BIG_KEY, CELL_FLAG, C_KEY},
    {"", 0, CELL_FLAG, 0},
    {"", 0, CELL_FLAG, 0},
};
#define GRID_CELLS (sizeof grid_cells / sizeof grid_cells[0])
#define GRID_ROWS ((GRID_CELLS + GRID_COLUMNS - 1) / GRID_COLUMNS)

float item_grid_width(void) {
    return GRID_COLUMNS * (CELL_W + CELL_GAP) + CELL_GAP;
}

float item_grid_height(void) {
    return GRID_ROWS * (CELL_H + CELL_GAP) + CELL_GAP;
}

/* "Label" or "Label 2": the label cut to 7 letters, then the level or count. */
static unsigned int cell_text(char* dst, const grid_cell* c, int amount) {
    unsigned int len = 0, i;

    for (i = 0; c->label[i] && i < 8; i++) {
        dst[len++] = c->label[i];
    }
    if (amount > 0 && c->kind != CELL_FLAG && (amount > 1 || c->kind == CELL_COUNT || c->kind == CELL_SHARDS)) {
        char digits[6];
        unsigned int n = 0;
        unsigned int v = (unsigned int)amount;

        dst[len++] = ' ';
        do {
            digits[n++] = (char)('0' + v % 10);
            v /= 10;
        } while (v && n < sizeof digits);
        while (n) {
            dst[len++] = digits[--n];
        }
    }
    dst[len] = '\0';
    return len;
}

/* The host reads elements and texts from the mod's own memory, so they are static, not on the stack. */
static wwhd_hud_element e;
static char text[20];

void item_grid_draw(u32 list, float x, float y) {
    unsigned int i;

    e = (wwhd_hud_element){
        .kind = WWHD_HUD_RECT, .anchor = WWHD_HUD_TOP_LEFT,
        .x = x, .y = y, .w = item_grid_width(), .h = item_grid_height(),
        .thickness = 1, .u1 = 1, .v1 = 1, .rgba = 0x000000A0u
    };
    wwhd_hud_emit(list, &e);

    for (i = 0; i < GRID_CELLS; i++) {
        const grid_cell* c = &grid_cells[i];
        unsigned int len, col, row, k;
        int amount;
        float cx, cy;

        if (c->label[0] == '\0') {
            continue;
        }
        col = i % GRID_COLUMNS;
        row = i / GRID_COLUMNS;
        cx = x + CELL_GAP + (float)col * (CELL_W + CELL_GAP);
        cy = y + CELL_GAP + (float)row * (CELL_H + CELL_GAP);

        if (c->kind == CELL_SHARDS) {
            amount = 0;
            for (k = 0; k < 8; k++) {
                amount += checks_item(c->item + k) > 0;
            }
        } else {
            amount = checks_item(c->item);
        }

        e = (wwhd_hud_element){
            .kind = WWHD_HUD_RECT, .anchor = WWHD_HUD_TOP_LEFT,
            .x = cx, .y = cy, .w = CELL_W, .h = CELL_H,
            .thickness = 1, .u1 = 1, .v1 = 1,
            .rgba = amount > 0 ? 0x30486CE0u : 0x181818C0u
        };
        wwhd_hud_emit(list, &e);

        len = cell_text(text, c, amount);
        e = (wwhd_hud_element){
            .kind = WWHD_HUD_TEXT, .anchor = WWHD_HUD_TOP_LEFT,
            .x = cx + 4.0f, .y = cy + 5.0f, .size = CELL_TEXT, .thickness = 1, .u1 = 1, .v1 = 1,
            .rgba = amount > 0 ? c->color : 0x707070FFu, .text = text, .text_bytes = len
        };
        wwhd_hud_emit(list, &e);
    }
}

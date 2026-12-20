#include "hud.h"
#include "checks.h"
#include "collected.h"
#include "atlog.h"
#include "wwhd_guest.h"
#include "wwhd/actor.h"
#include "wwhd/data.h"

/*
 * Sea Chart Tracker view. A small chart anchored to the bottom left of the TV picture: the Great Sea's 49 squares
 * with the game's own island art, the number of checks you can do on each one now, and a badge for the dungeon on
 * its island. D-pad down flips: chart -> checks where you are (page by page) -> hidden -> chart.
 * Nothing moves on its own.
 */

#define CELL 26.0f
#define STEP 27.0f
#define PAD 4.0f
#define MARGIN 16.0f
#define CHART_W (PAD * 2.0f + STEP * 7.0f - 1.0f)
#define CHART_H (PAD * 2.0f + STEP * 7.0f - 1.0f)
#define LIST_W 320.0f
#define LIST_ROWS 12
#define LIST_LINE 15.0f
#define DPAD_DOWN 0x0100u

#define C_DONE_SHADE 0x000000A8u
#define C_EMPTY_SHADE 0x00000050u
#define C_OPEN 0x2EAE4AFFu
#define C_LEFT 0xC8463CFFu
#define C_DONE 0x6E6E6EFFu
#define C_HERE 0xFFD24AFFu

static const char* const sector_names[49] = {
    "Forsaken Fortress Sector", "Star Island", "Northern Fairy Island", "Gale Isle", "Crescent Moon Island",
    "Seven Star Isles", "Overlook Island",
    "Four Eye Reef", "Mother & Child Isles", "Spectacle Island", "Windfall Island", "Pawprint Isle",
    "Dragon Roost Island", "Flight Control Platform",
    "Western Fairy Island", "Rock Spire Isle", "Tingle Island", "Northern Triangle Island", "Eastern Fairy Island",
    "Fire Mountain", "Star Belt Archipelago",
    "Three Eye Reef", "Greatfish Isle", "Cyclops Reef", "Six Eye Reef", "Tower of the Gods Sector",
    "Eastern Triangle Island", "Thorned Fairy Island",
    "Needle Rock Isle", "Islet of Steel", "Stone Watcher Island", "Southern Triangle Island", "Private Oasis",
    "Bomb Island", "Birds Peak Rock",
    "Diamond Steppe Island", "Five Eye Reef", "Shark Island", "Southern Fairy Island", "Ice Ring Isle",
    "Forest Haven", "Cliff Plateau Isles",
    "Horseshoe Island", "Outset Island", "Headstone Island", "Two Eye Reef", "Angular Isles", "Boating Course",
    "Five Star Isles",
};

/* Dungeons drawn as a badge on their island's square (sector numbers 1..49). */
enum { D_FF, D_DRC, D_FW, D_TOTG, D_ET, D_WT, D_HC, D_GT, D_COUNT };
static const char* const dungeon_names[D_COUNT] = {
    "Forsaken Fortress", "Dragon Roost Cavern", "Forbidden Woods", "Tower of the Gods", "Earth Temple",
    "Wind Temple", "Hyrule Castle", "Ganon's Tower",
};
static const unsigned char dungeon_sector[D_COUNT] = { 1, 13, 41, 26, 45, 4, 26, 26 };

static unsigned char sector_region[49];
static unsigned char dungeon_region[D_COUNT];
static unsigned char region_mail = 0xFF, region_sea = 0xFF;
static unsigned short left_in[LG_REGIONS];
static unsigned int seen_rev = 0xFFFFFFFFu;
static int names_ready;

static u32 art[49];
static u32 skull;
static unsigned int art_retry_step;
static unsigned long long art_epoch;

enum { VIEW_CHART, VIEW_HERE, VIEW_HIDDEN };
static int view = VIEW_CHART;
static unsigned int here_page;
static unsigned int last_buttons;

static int cur_sector;            /* 1..49, the square Link is on or last was on */
static int at_sea;                /* on the Great Sea stage: the game shows its compass and clock in the corner */
static float link_x, link_z;
static short link_yaw;
static u32 ship;
#define COMPASS_ROOM 96.0f        /* height kept free for the game's compass and clock (bottom left, at sea) */
static unsigned int here_region = 0xFFFFFFFFu;
static int busy;                  /* a cutscene, talk or stage change: draw nothing */
static unsigned long long view_rev = ~0ull, dpad_rev = ~0ull;
static int opt_dpad = 1;

static int str_eq(const char* a, const char* b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
static int starts(const char* s, const char* p) {
    while (*p) { if (*s++ != *p++) return 0; }
    return 1;
}
static unsigned char find_region(const char* name) {
    unsigned int r;
    for (r = 0; r < LG_REGIONS; r++) {
        if (str_eq(logic_region_name(r), name)) return (unsigned char)r;
    }
    autotracker_log("map", name);
    return 0xFF;
}
static void init_names(void) {
    unsigned int i;
    if (names_ready) return;
    for (i = 0; i < 49; i++) sector_region[i] = find_region(sector_names[i]);
    for (i = 0; i < D_COUNT; i++) dungeon_region[i] = find_region(dungeon_names[i]);
    region_mail = find_region("Mailbox");
    region_sea = find_region("Great Sea");
    names_ready = 1;
}
static void refresh_counts(void) {
    unsigned int l, rev = checks_revision();
    if (rev == seen_rev) return;
    seen_rev = rev;
    for (l = 0; l < LG_REGIONS; l++) left_in[l] = 0;
    for (l = 0; l < LG_LOCS; l++) {
        if (checks_in_scope(l) && !collected_is(l)) left_in[lg_loc_region[l]]++;
    }
}
static unsigned int avail(unsigned int r) { return r < LG_REGIONS ? checks_region_available(r) : 0; }
static unsigned int left(unsigned int r) { return r < LG_REGIONS ? left_in[r] : 0; }
static unsigned int total(unsigned int r) { return r < LG_REGIONS ? checks_region_total(r) : 0; }

/* Where Link is: the dungeon of the stage, else the sea square he is on (kept for houses and caves). */
static int stage_dungeon(const char* s) {
    if (starts(s, "majroom") || starts(s, "ma2room") || starts(s, "ma3room") || starts(s, "MajyuE") ||
        starts(s, "Mjtower") || starts(s, "M2tower")) return D_FF;
    if (starts(s, "M_NewD2") || starts(s, "M_Drag") || starts(s, "M_DragB")) return D_DRC;
    if (starts(s, "kindan") || starts(s, "kinBOSS") || starts(s, "kinMB")) return D_FW;
    if (starts(s, "Siren")) return D_TOTG;
    if (starts(s, "M_Dai")) return D_ET;
    if (starts(s, "kaze")) return D_WT;
    if (starts(s, "Hyrule") || starts(s, "Hyroom") || starts(s, "kenroom")) return D_HC;
    if (starts(s, "GanonA") || starts(s, "GanonB") || starts(s, "GanonC") || starts(s, "GanonD") ||
        starts(s, "GanonE") || starts(s, "GanonJ") || starts(s, "GanonK") || starts(s, "GanonL") ||
        starts(s, "GanonM") || starts(s, "GanonN") || starts(s, "GTower") || starts(s, "Xboss")) return D_GT;
    return -1;
}
static void read_place(void* link) {
    u8* play = wwhd_play_get();
    char stage[9];
    int i, ended = 0, d;
    fopAc_ac_c* a = (fopAc_ac_c*)link;

    if (!play) { busy = 1; return; }
    busy = play[WWHD_PLAY_ENABLE_NEXT_STAGE_OFFSET] || play[WWHD_PLAY_EVENT_RUNNING_OFFSET];
    for (i = 0; i < 8; i++) {
        char ch = ended ? 0 : (char)play[WWHD_PLAY_START_STAGE_NAME_OFFSET + i];
        if (!ch) ended = 1;
        stage[i] = ch;
    }
    stage[8] = 0;
    at_sea = str_eq(stage, "sea");
    if (at_sea && a) {
        float x = a->current.pos.x, z = a->current.pos.z;
        link_x = x; link_z = z; link_yaw = a->shape_angle.y;
        if (x > -350000.0f && x < 350000.0f && z > -350000.0f && z < 350000.0f) {
            int col = (int)(x / 100000.0f + 3.5f), row = (int)(z / 100000.0f + 3.5f);
            if (col >= 0 && col < 7 && row >= 0 && row < 7) cur_sector = row * 7 + col + 1;
        }
    }
    if (cur_sector < 1 || cur_sector > 49) cur_sector = 44;  /* Outset until Link is seen at sea */
    d = stage_dungeon(stage);
    init_names();
    here_region = d >= 0 ? dungeon_region[d] : sector_region[cur_sector - 1];
}

/* sin and cos without a maths library (good to about 0.001) */
static float fsin(float x) {
    const float pi = 3.14159265f, tau = 6.28318531f;
    float x2;
    while (x > pi) x -= tau;
    while (x < -pi) x += tau;
    if (x > pi / 2.0f) x = pi - x;
    else if (x < -pi / 2.0f) x = -pi - x;
    x2 = x * x;
    return x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f)));
}
static float fcos(float x) { return fsin(x + 1.57079633f); }

/* ---- drawing ---- */
static wwhd_hud_element el;
static void rect(u32 list, float x, float y, float w, float h, u32 rgba) {
    el = (wwhd_hud_element){ .kind = WWHD_HUD_RECT, .anchor = WWHD_HUD_TOP_LEFT, .x = x, .y = y, .w = w, .h = h,
                             .thickness = 1, .u1 = 1, .v1 = 1, .rgba = rgba };
    wwhd_hud_emit(list, &el);
}
static void outline(u32 list, float x, float y, float w, float h, float t, u32 rgba) {
    el = (wwhd_hud_element){ .kind = WWHD_HUD_RECT_OUTLINE, .anchor = WWHD_HUD_TOP_LEFT, .x = x, .y = y, .w = w,
                             .h = h, .thickness = t, .u1 = 1, .v1 = 1, .rgba = rgba };
    wwhd_hud_emit(list, &el);
}
static void circle(u32 list, float cx, float cy, float r, u32 rgba) {
    el = (wwhd_hud_element){ .kind = WWHD_HUD_CIRCLE, .anchor = WWHD_HUD_TOP_LEFT, .x = cx, .y = cy, .size = r,
                             .thickness = 1, .u1 = 1, .v1 = 1, .rgba = rgba };
    wwhd_hud_emit(list, &el);
}
static void image(u32 list, u32 img, float x, float y, float w, float h, u32 rgba) {
    el = (wwhd_hud_element){ .kind = WWHD_HUD_IMAGE, .anchor = WWHD_HUD_TOP_LEFT, .x = x, .y = y, .w = w, .h = h,
                             .thickness = 1, .u1 = 1, .v1 = 1, .rgba = rgba, .image = img };
    wwhd_hud_emit(list, &el);
}
/* Text needs a buffer that lives past the call: a ring of small static lines. */
static char text_ring[48][40];
static unsigned int text_next;
static void text(u32 list, float x, float y, float size, u32 rgba, const char* s) {
    char* buf = text_ring[text_next++ % 48];
    unsigned int n = 0;
    while (s[n] && n < 39) { buf[n] = s[n]; n++; }
    buf[n] = 0;
    el = (wwhd_hud_element){ .kind = WWHD_HUD_TEXT, .anchor = WWHD_HUD_TOP_LEFT, .x = x, .y = y, .size = size,
                             .thickness = 1, .u1 = 1, .v1 = 1, .rgba = rgba, .text = buf, .text_bytes = n };
    wwhd_hud_emit(list, &el);
}
static void num_str(char* out, unsigned int v) {
    char d[6]; unsigned int n = 0, i = 0;
    do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 5);
    while (n) out[i++] = d[--n];
    out[i] = 0;
}
/* A number centred on (cx, cy), with a dark shadow so it reads over any art. */
static void number(u32 list, float cx, float cy, float size, u32 rgba, unsigned int v) {
    char s[8]; unsigned int n = 0;
    float w;
    num_str(s, v);
    while (s[n]) n++;
    w = (float)n * size * 0.55f;
    text(list, cx - w / 2.0f + 1.0f, cy - size / 2.0f + 1.0f, size, 0x000000E0u, s);
    text(list, cx - w / 2.0f, cy - size / 2.0f, size, rgba, s);
}

/* A mod may hold 32 images: the skull, the ship and 30 islands. Island art is kept for the squares that still
 * have something left (the dark ones stay plain), first come first served, and released when a square is done. */
#define ART_MAX 31
static int square_bright(unsigned int i);
static void load_art(void) {
    unsigned int i, held = 0, step = wwhd_logic_step();
    unsigned long long ep = wwhd_hud_epoch();
    static const char hex[] = "0123456789abcdef";
    static char spec[64];

    if (ep != art_epoch) {
        art_epoch = ep;
        for (i = 0; i < 49; i++) art[i] = 0;
        skull = ship = 0;
        art_retry_step = 0;
    }
    for (i = 0; i < 49; i++) {
        if (art[i] && !square_bright(i)) { wwhd_hud_release(art[i]); art[i] = 0; }
        if (art[i]) held++;
    }
    if (art_retry_step && step - art_retry_step < 120) return;
    art_retry_step = step ? step : 1;
    if (!skull) skull = wwhd_hud_texture(WWHD_HUD_GAME, "DungeonMapBoss_00/MapBossIcon_00^q");
    for (i = 0; i < 49 && held < ART_MAX; i++) {
        const char* a = "BtnMapBalloon_00/r";
        const char* b = "_b^t#P_DummyMapBig_00";
        unsigned int k = 0, room = i + 1;
        if (art[i] || !square_bright(i)) continue;
        while (*a) spec[k++] = *a++;
        spec[k++] = hex[room >> 4 & 15];
        spec[k++] = hex[room & 15];
        while (*b) spec[k++] = *b++;
        spec[k] = 0;
        art[i] = wwhd_hud_texture(WWHD_HUD_GAME, spec);
        if (art[i]) held++;
    }
}

/* The dungeon on sector s (1..49) whose badge is drawn there, and its open/left counts (Hyrule and Ganon's Tower
 * fold into the Tower of the Gods). */
static void dungeon_counts(unsigned int s, unsigned int* a, unsigned int* l) {
    unsigned int d;
    *a = *l = 0;
    for (d = 0; d < D_COUNT; d++) {
        if (dungeon_sector[d] != s) continue;
        *a += avail(dungeon_region[d]);
        *l += left(dungeon_region[d]);
    }
}

static int square_bright(unsigned int i) {
    unsigned int da, dl;
    dungeon_counts(i + 1, &da, &dl);
    return left(sector_region[i]) + dl > 0;
}

static float bottom_edge(void) {
    return 720.0f - MARGIN - (at_sea ? COMPASS_ROOM : 0.0f);
}

static void draw_chart(u32 list) {
    float x0 = MARGIN, y0 = bottom_edge() - CHART_H;
    unsigned int i;

    load_art();
    rect(list, x0, y0, CHART_W, CHART_H, 0x0A2238D0u);
    for (i = 0; i < 49; i++) {
        unsigned int r = sector_region[i], da, dl, a;
        float cx = x0 + PAD + (float)(i % 7) * STEP, cy = y0 + PAD + (float)(i / 7) * STEP;
        dungeon_counts(i + 1, &da, &dl);
        rect(list, cx, cy, CELL, CELL, 0x2C6FA8FFu);
        if (art[i]) image(list, art[i], cx, cy, CELL, CELL, 0xFFFFFFFFu);
        /* bright while something is left here (now or later), dark when nothing is */
        if (!square_bright(i)) rect(list, cx, cy, CELL, CELL, C_DONE_SHADE);
        /* the square Link is on also counts what can be done from anywhere: the open sea and the mail */
        a = avail(r);
        if ((int)i + 1 == cur_sector) a += avail(region_sea) + avail(region_mail);
        if (a) {
            circle(list, cx + CELL - 8.0f, cy + CELL - 8.0f, 8.0f, C_OPEN);
            number(list, cx + CELL - 8.0f, cy + CELL - 8.0f, 12.0f, 0xFFFFFFFFu, a);
        }
        if (da) {
            if (skull) image(list, skull, cx - 1.0f, cy - 1.0f, 15.0f, 15.0f, 0x58FF6AFFu);
            else circle(list, cx + 6.0f, cy + 6.0f, 7.0f, C_OPEN);
            number(list, cx + 6.5f, cy + 7.0f, 10.0f, 0xFFFFFFFFu, da);
        }
    }
    /* where Link is */
    if (cur_sector >= 1 && cur_sector <= 49) {
        unsigned int q = (unsigned int)cur_sector - 1;
        outline(list, x0 + PAD + (float)(q % 7) * STEP - 1.0f, y0 + PAD + (float)(q / 7) * STEP - 1.0f,
                CELL + 2.0f, CELL + 2.0f, 2.0f, C_HERE);
    }
    /* Link at his exact place: a solid yellow triangle pointing the way he faces (yaw 0 faces +Z, down the chart) */
    if (at_sea) {
        float fx = link_x / 100000.0f + 3.5f, fz = link_z / 100000.0f + 3.5f;
        if (fx >= 0.0f && fx < 7.0f && fz >= 0.0f && fz < 7.0f) {
            float px = x0 + PAD + fx * STEP, py = y0 + PAD + fz * STEP;
            float a = (float)link_yaw * (6.28318531f / 65536.0f);
            float dx = fsin(a), dy = fcos(a);       /* forward on the chart */
            float tx = px + dx * 8.0f, ty = py + dy * 8.0f;            /* tip */
            float bx = px - dx * 5.0f, by = py - dy * 5.0f;            /* middle of the back edge */
            float lx = bx - dy * 5.5f, ly = by + dx * 5.5f;            /* back corners */
            float rx = bx + dy * 5.5f, ry = by - dx * 5.5f;
            int k;
            for (k = 0; k <= 10; k++) {   /* filled: lines from the tip to points along the back edge */
                float t = (float)k / 10.0f, ex = lx + (rx - lx) * t, ey = ly + (ry - ly) * t;
                el = (wwhd_hud_element){ .kind = WWHD_HUD_LINE, .anchor = WWHD_HUD_TOP_LEFT, .x = tx, .y = ty,
                                         .w = ex - tx, .h = ey - ty, .thickness = 2.0f, .u1 = 1, .v1 = 1,
                                         .rgba = 0xFFD000FFu };
                wwhd_hud_emit(list, &el);
            }
        }
    }
}

/* The list for the place Link is in: its checks (open, then not yet reachable, then done); on an island also the
 * open sea and mail checks that are open now, each under a heading. Headings are entries >= HEAD_SEA. */
#define HEAD_SEA 0x8000u
#define HEAD_MAIL 0x8001u
static int here_is_island(void) {
    unsigned int d;
    for (d = 0; d < D_COUNT; d++) if (dungeon_region[d] == here_region) return 0;
    return 1;
}
static unsigned int add_open(unsigned int* out, unsigned int n, unsigned int cap, unsigned int region, unsigned int head) {
    unsigned int l, start = n;
    if (region >= LG_REGIONS || !avail(region)) return n;
    if (n < cap) out[n++] = head;
    for (l = 0; l < LG_LOCS && n < cap; l++) {
        if (lg_loc_region[l] == region && checks_in_scope(l) && !collected_is(l) && checks_state(l) == CHECK_AVAILABLE)
            out[n++] = l;
    }
    return n == start + 1 ? start : n;
}
static unsigned int here_list(unsigned int* out, unsigned int cap) {
    unsigned int l, n = 0, pass;
    if (here_region >= LG_REGIONS) return 0;
    for (pass = 0; pass < 3; pass++) {
        for (l = 0; l < LG_LOCS && n < cap; l++) {
            int done, open;
            if (lg_loc_region[l] != here_region || !checks_in_scope(l)) continue;
            done = collected_is(l);
            open = !done && checks_state(l) == CHECK_AVAILABLE;
            if ((pass == 0 && open) || (pass == 1 && !done && !open) || (pass == 2 && done)) out[n++] = l;
        }
    }
    if (here_is_island()) {
        n = add_open(out, n, cap, region_sea, HEAD_SEA);
        n = add_open(out, n, cap, region_mail, HEAD_MAIL);
    }
    return n;
}
static unsigned int here_pages(void) {
    static unsigned int ids[LG_LOCS + 2];
    unsigned int n = here_list(ids, LG_LOCS + 2);
    return n ? (n + LIST_ROWS - 1) / LIST_ROWS : 1;
}
static void draw_here(u32 list) {
    static unsigned int ids[LG_LOCS + 2];
    unsigned int n = here_list(ids, LG_LOCS + 2), pages = n ? (n + LIST_ROWS - 1) / LIST_ROWS : 1;
    unsigned int first, rows, i;
    float h, x0 = MARGIN, y0;
    const char* reg;
    char title[40];
    unsigned int k = 0;

    if (here_page >= pages) here_page = pages - 1;
    first = here_page * LIST_ROWS;
    rows = n > first ? n - first : 0;
    if (rows > LIST_ROWS) rows = LIST_ROWS;
    h = PAD * 2.0f + 18.0f + LIST_LINE * (float)(rows ? rows : 1);
    y0 = bottom_edge() - h;
    rect(list, x0, y0, LIST_W, h, 0x0A2238D8u);

    reg = here_region < LG_REGIONS ? logic_region_name(here_region) : "";
    while (reg[k] && k < 30) { title[k] = reg[k]; k++; }
    if (pages > 1) { title[k++] = ' '; num_str(title + k, here_page + 1); while (title[k]) k++;
                     title[k++] = '/'; num_str(title + k, pages); while (title[k]) k++; }
    title[k] = 0;
    text(list, x0 + PAD + 2.0f, y0 + PAD, 14.0f, C_HERE, title);

    if (!rows) {
        text(list, x0 + PAD + 2.0f, y0 + PAD + 18.0f, 12.0f, 0xC0C0C0FFu, "No checks here");
        return;
    }
    for (i = 0; i < rows; i++) {
        unsigned int l = ids[first + i], j = 0, m = 0;
        float ly = y0 + PAD + 18.0f + LIST_LINE * (float)i;
        const char* name;
        int done, open;
        char line[40];
        if (l >= HEAD_SEA) {
            text(list, x0 + PAD + 2.0f, ly, 12.0f, C_HERE, l == HEAD_SEA ? "Out at sea" : "Mail");
            continue;
        }
        name = logic_location_name(l);
        done = collected_is(l);
        open = !done && checks_state(l) == CHECK_AVAILABLE;
        /* drop the "Place - " prefix */
        for (j = 0; name[j]; j++) {
            if (name[j] == ' ' && name[j + 1] == '-' && name[j + 2] == ' ') { name += j + 3; break; }
        }
        while (name[m] && m < 38) { line[m] = name[m]; m++; }
        line[m] = 0;
        if (open || done) circle(list, x0 + PAD + 7.0f, ly + 6.0f, 4.0f, open ? C_OPEN : C_DONE);
        text(list, x0 + PAD + 16.0f, ly, 12.0f, done ? 0x8A8A8AFFu : open ? 0xFFFFFFFFu : 0xB0B0B0FFu, line);
    }
}

static void draw(u32 list) {
    text_next = 0;
    if (busy || view == VIEW_HIDDEN || !checks_loaded()) return;
    init_names();
    refresh_counts();
    if (view == VIEW_CHART) draw_chart(list);
    else draw_here(list);
}

/* The View menu option picks the view directly (works on touch controls and when an item
   sits on D-pad down). Changing it in the menu applies at once. */
static void read_options(void) {
    unsigned long long r = wwhd_config_changed("view");
    if (r != view_rev) {
        char v[24];
        view_rev = r;
        v[0] = 0;
        wwhd_config_string("view", v, sizeof v);
        if (v[0] == 'H') view = VIEW_HIDDEN;
        else if (v[0] == 'C' && v[1] == 'h' && v[2] == 'e') { view = VIEW_HERE; here_page = 0; }
        else view = VIEW_CHART;
    }
    r = wwhd_config_changed("dpad");
    if (r != dpad_rev) { dpad_rev = r; opt_dpad = wwhd_config_bool("dpad", 1); }
}

/* D-pad down (optional shortcut): chart -> here (each page) -> hidden -> chart. */
static void poll_input(void) {
    wwhd_input_state in;
    unsigned int pressed;
    read_options();
    wwhd_input_read(&in);
    pressed = in.buttons & ~last_buttons;
    last_buttons = in.buttons;
    if (!opt_dpad || !(pressed & DPAD_DOWN) || busy) return;
    if (view == VIEW_CHART) { view = VIEW_HERE; here_page = 0; }
    else if (view == VIEW_HERE) {
        if (here_page + 1 < here_pages()) here_page++;
        else view = VIEW_HIDDEN;
    } else view = VIEW_CHART;
}

void hud_update(void* link) {
    read_place(link);
    if (checks_loaded()) { init_names(); refresh_counts(); }
    poll_input();
    wwhd_hud_register(draw, WWHD_HUD_TV);
}

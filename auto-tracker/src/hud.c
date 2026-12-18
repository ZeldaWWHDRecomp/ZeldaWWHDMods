#include "hud.h"
#include "checks.h"
#include "atlog.h"
#include "wwhd_guest.h"

/*
 * The on-screen panel: a heading with the totals, then one region at a time with the checks the player can do
 * there. "+" marks a check the save's items prove reachable, "?" a check that is reachable only if items the save
 * cannot show (charts, trading-quest items, used small keys) are held. The panel moves to the next region (or the
 * next page of a long region) every few seconds; a tap or click on it moves on at once and pauses the cycling.
 */

#define MAX_ROWS 14
#define LINE_CHARS 64
#define NAME_CHARS 42
#define PANEL_X 16.0f
#define PANEL_Y 128.0f
#define PANEL_W 440.0f
#define TEXT_SIZE 20.0f
#define LINE_H 25.0f
#define PAUSE_SECONDS 20.0f

/* Lines: heading, region, rows, footer. */
static char lines[MAX_ROWS + 4][LINE_CHARS];
static unsigned int line_color[MAX_ROWS + 4];
static unsigned int line_count;

static wwhd_hud_element element;

static unsigned int current_region;
static unsigned int current_page;
static float timer;
static float pause_left;
static int advance_requested;

/* Option values, read again when their revision changes. */
static unsigned long long opt_rev[4];
static int opt_show;
static int opt_rows;
static int opt_seconds;


static void append_text_to_line(char* dst, unsigned int* len, const char* text) {
    while (*text && *len + 1 < LINE_CHARS) {
        dst[(*len)++] = *text++;
    }
    dst[*len] = '\0';
}

static void append_number_to_line(char* dst, unsigned int* len, unsigned int value) {
    char digits[10];
    unsigned int n = 0;

    do {
        digits[n++] = (char)('0' + value % 10);
        value /= 10;
    } while (value && n < sizeof digits);

    while (n && *len + 1 < LINE_CHARS) {
        dst[(*len)++] = digits[--n];
    }
    dst[*len] = '\0';
}

static void add_summary_line(unsigned int color, const char* a, unsigned int n1, const char* b, unsigned int n2,
                     const char* c, unsigned int n3, const char* d) {
    char* dst;
    unsigned int len = 0;

    if (line_count >= MAX_ROWS + 4) {
        return;
    }
    dst = lines[line_count];
    dst[0] = '\0';
    append_text_to_line(dst, &len, a);
    if (n1 != 0xFFFFFFFFu) append_number_to_line(dst, &len, n1);
    append_text_to_line(dst, &len, b);
    if (n2 != 0xFFFFFFFFu) append_number_to_line(dst, &len, n2);
    append_text_to_line(dst, &len, c);
    if (n3 != 0xFFFFFFFFu) append_number_to_line(dst, &len, n3);
    append_text_to_line(dst, &len, d);
    line_color[line_count++] = color;
}
#define NONE 0xFFFFFFFFu

/* A check's name without its region prefix ("Windfall Island - "), cut to fit the panel. */
static void add_check_line(unsigned int l, unsigned int region) {
    const char* name = logic_location_name(l);
    const char* reg = logic_region_name(region);
    char* dst;
    unsigned int len = 0, i = 0;

    if (line_count >= MAX_ROWS + 4) {
        return;
    }

    while (reg[i] && name[i] == reg[i]) {
        i++;
    }
    if (reg[i] == '\0' && name[i] == ' ' && name[i + 1] == '-' && name[i + 2] == ' ') {
        name += i + 3;
    }

    dst = lines[line_count];
    dst[0] = '\0';
    append_text_to_line(dst, &len, "+ ");
    for (i = 0; name[i] && i < NAME_CHARS; i++) {
        dst[len++] = name[i];
    }
    if (name[i]) {
        dst[len++] = '.';
        dst[len++] = '.';
    }
    dst[len] = '\0';
    line_color[line_count++] = 0x80FF80FFu;
}

static void read_hud_options(void) {
    unsigned long long r;

    r = wwhd_config_changed("hud");
    if (r != opt_rev[0]) { opt_rev[0] = r; opt_show = wwhd_config_bool("hud", 1); }
    r = wwhd_config_changed("rows");
    if (r != opt_rev[2]) {
        opt_rev[2] = r;
        opt_rows = wwhd_config_int("rows", 8);
        if (opt_rows < 3) opt_rows = 3;
        if (opt_rows > MAX_ROWS) opt_rows = MAX_ROWS;
    }
    r = wwhd_config_changed("seconds");
    if (r != opt_rev[3]) {
        opt_rev[3] = r;
        opt_seconds = wwhd_config_int("seconds", 6);
        if (opt_seconds < 2) opt_seconds = 2;
    }
}

static unsigned int count_visible_in_region(unsigned int r) {
    return checks_region_available(r);
}

/* The region after `r` that has something to show, wrapping around; LG_REGIONS when none has. */
static unsigned int next_visible_region(unsigned int r) {
    unsigned int i;

    for (i = 1; i <= LG_REGIONS; i++) {
        unsigned int c = (r + i) % LG_REGIONS;
        if (count_visible_in_region(c)) {
            return c;
        }
    }
    return LG_REGIONS;
}

static void build_panel_lines(float dt) {
    unsigned int l, shown = 0, skipped = 0, n, pages, skip;

    line_count = 0;

    add_summary_line(0xFFFFFFFFu, "Checks: ", checks_available(), " available, ", checks_done(), " done / ",
             checks_total(), "");
    if (seed_settings()) {
        add_summary_line(0xC0C0C0FFu, "Seed: ", NONE, seed_settings()->seed, NONE, "", NONE, "");
    }

    if (count_visible_in_region(current_region) == 0) {
        current_region = next_visible_region(current_region);
        current_page = 0;
        timer = 0.0f;
    }
    if (current_region >= LG_REGIONS) {
        current_region = 0;
        add_summary_line(0xC0C0C0FFu, "Nothing reachable yet", NONE, "", NONE, "", NONE, "");
        return;
    }

    /* Advance on the timer or on a tap. */
    n = count_visible_in_region(current_region);
    pages = (n + (unsigned int)opt_rows - 1) / (unsigned int)opt_rows;

    if (pause_left > 0.0f) {
        pause_left -= dt;
    } else {
        timer += dt;
    }
    if (advance_requested || timer >= (float)opt_seconds) {
        timer = 0.0f;
        if (advance_requested) {
            pause_left = PAUSE_SECONDS;
            current_page = pages;  /* skip the rest of this region */
        } else {
            current_page++;
        }
        advance_requested = 0;
        if (current_page >= pages) {
            current_region = next_visible_region(current_region);
            current_page = 0;
            if (current_region >= LG_REGIONS) {
                current_region = 0;
                return;
            }
            n = count_visible_in_region(current_region);
            pages = (n + (unsigned int)opt_rows - 1) / (unsigned int)opt_rows;
        }
    }

    add_summary_line(0xFFD060FFu, logic_region_name(current_region), NONE, "  ", checks_region_available(current_region),
             " / ", checks_region_total(current_region), "");
    if (pages > 1) {
        char* dst = lines[line_count - 1];
        unsigned int len = 0;
        while (dst[len]) len++;
        append_text_to_line(dst, &len, "  (");
        append_number_to_line(dst, &len, current_page + 1);
        append_text_to_line(dst, &len, "/");
        append_number_to_line(dst, &len, pages);
        append_text_to_line(dst, &len, ")");
    }

    skip = current_page * (unsigned int)opt_rows;
    for (l = 0; l < LG_LOCS && shown < (unsigned int)opt_rows; l++) {
        if (lg_loc_region[l] != current_region || checks_state(l) != CHECK_AVAILABLE) continue;
        if (skipped++ < skip) continue;
        add_check_line(l, current_region);
        shown++;
    }
}

/* What is shown: the panel and the item grid, the item grid alone, or only a small "Tracker" tab. */
enum { VIEW_ALL, VIEW_ITEMS, VIEW_HIDDEN };
static int view_mode = VIEW_ALL;
static int opt_items = 1;
static int opt_toggle_buttons;
static unsigned int last_buttons;
static unsigned long long toggle_rev, items_rev;

#define TAB_W 96.0f
#define TAB_H 30.0f
#define GRID_MARGIN 16.0f
#define GRID_TOP 16.0f

/* Touch areas in layout units (+y up), one per claim slot: 0 panel, 1 tab, 2 item grid. */
static float area[3][4];
static int area_on[3];

static float picture_aspect(void) {
    double wide = 0.0;

    if (wwhd_setting_get("display.aspect", WWHD_SETTING_F64, &wide, 8) == 8 && wide >= 1.0) {
        return (float)wide;
    }
    return 16.0f / 9.0f;
}

static void set_area(unsigned int slot, int on, float x0, float y0, float x1, float y1) {
    if (on && (!area_on[slot] || area[slot][0] != x0 || area[slot][1] != y0 || area[slot][2] != x1 ||
               area[slot][3] != y1)) {
        wwhd_touch_claim(slot, x0, y0, x1, y1);
        area[slot][0] = x0; area[slot][1] = y0; area[slot][2] = x1; area[slot][3] = y1;
        area_on[slot] = 1;
    } else if (!on && area_on[slot]) {
        wwhd_touch_claim(slot, 0, 0, 0, 0);
        area_on[slot] = 0;
    }
}

static void read_view_options(void) {
    unsigned long long r;
    char choice[16];

    r = wwhd_config_changed("items");
    if (r != items_rev) { items_rev = r; opt_items = wwhd_config_bool("items", 1); }
    r = wwhd_config_changed("toggle");
    if (r != toggle_rev) {
        toggle_rev = r;
        choice[0] = '\0';
        wwhd_config_string("toggle", choice, sizeof choice);
        /* VPAD bits: R3 0x20000, L3 0x40000, Minus 0x4, Plus 0x8. */
        switch (choice[0]) {
            case 'R': opt_toggle_buttons = 0x00020000; break;
            case 'L': opt_toggle_buttons = 0x00040000; break;
            case 'M': opt_toggle_buttons = 0x0004; break;
            case 'P': opt_toggle_buttons = 0x0008; break;
            default: opt_toggle_buttons = 0; break;
        }
    }
}

static void next_view(void) {
    view_mode = view_mode == VIEW_ALL ? (opt_items ? VIEW_ITEMS : VIEW_HIDDEN)
              : view_mode == VIEW_ITEMS ? VIEW_HIDDEN : VIEW_ALL;
    autotracker_log("view", view_mode == VIEW_ALL ? "panel and items" : view_mode == VIEW_ITEMS ? "items only" : "hidden");
}

/* The chosen button (a new press) cycles the view. */
static void poll_toggle_button(void) {
    wwhd_input_state in;
    unsigned int pressed;

    if (!opt_toggle_buttons) {
        return;
    }
    wwhd_input_read(&in);
    pressed = in.buttons & ~last_buttons;
    last_buttons = in.buttons;
    if (pressed & (unsigned int)opt_toggle_buttons) {
        next_view();
    }
}

static void update_touch_areas(int panel_on, int grid_on, int tab_on) {
    float aspect = picture_aspect();
    float left = -360.0f * aspect;
    float right = 360.0f * aspect;
    float top = 360.0f;

    set_area(0, panel_on, left + PANEL_X, top - PANEL_Y - (LINE_H * (float)line_count + 12.0f), left + PANEL_X + PANEL_W,
             top - PANEL_Y);
    set_area(1, tab_on, left + PANEL_X, top - PANEL_Y - TAB_H, left + PANEL_X + TAB_W, top - PANEL_Y);
    set_area(2, grid_on, right - GRID_MARGIN - item_grid_width(), top - GRID_TOP - item_grid_height(),
             right - GRID_MARGIN, top - GRID_TOP);
}

static int hit(unsigned int slot, float x, float y) {
    return area_on[slot] && x >= area[slot][0] && x <= area[slot][2] && y >= area[slot][1] && y <= area[slot][3];
}

static void on_touch_event(const wwhd_touch_event* e) {
    if (e->kind != WWHD_TOUCH_UP) {
        return;
    }
    if (hit(1, e->x, e->y)) {
        view_mode = VIEW_ALL;
    } else if (hit(2, e->x, e->y)) {
        view_mode = VIEW_HIDDEN;  /* tap the item grid to put the tracker away */
    } else {
        advance_requested = 1;
    }
}

static void draw_text(u32 list, float x, float y, float size, unsigned int rgba, const char* text, unsigned int len) {
    static wwhd_hud_element t;
    t = (wwhd_hud_element){
        .kind = WWHD_HUD_TEXT, .anchor = WWHD_HUD_TOP_LEFT, .x = x, .y = y, .size = size, .thickness = 1,
        .u1 = 1, .v1 = 1, .rgba = rgba, .text = text, .text_bytes = len
    };
    wwhd_hud_emit(list, &t);
}

static void draw_panel(u32 list) {
    unsigned int i;
    float dt = (float)wwhd_logic_dt();
    int loaded_ok, panel_on, grid_on, tab_on;

    read_hud_options();
    read_view_options();

    if (!opt_show || !checks_loaded()) {
        static int told;
        if (opt_show && !told) { told = 1; autotracker_log("view", "waiting for a loaded save file"); }
        update_touch_areas(0, 0, 0);
        return;
    }
    loaded_ok = 1;
    poll_toggle_button();

    if (view_mode == VIEW_ITEMS && !opt_items) {
        view_mode = VIEW_ALL;
    }
    panel_on = loaded_ok && view_mode == VIEW_ALL;
    grid_on = opt_items && view_mode != VIEW_HIDDEN;
    tab_on = view_mode == VIEW_HIDDEN;

    if (panel_on) {
        build_panel_lines(dt);
    }
    update_touch_areas(panel_on, grid_on, tab_on);

    if (grid_on) {
        item_grid_draw(list, 720.0f * picture_aspect() - GRID_MARGIN - item_grid_width(), GRID_TOP);
    }

    if (tab_on) {
        element = (wwhd_hud_element){
            .kind = WWHD_HUD_RECT, .anchor = WWHD_HUD_TOP_LEFT,
            .x = PANEL_X, .y = PANEL_Y, .w = TAB_W, .h = TAB_H,
            .thickness = 1, .u1 = 1, .v1 = 1, .rgba = 0x000000A0u
        };
        wwhd_hud_emit(list, &element);
        draw_text(list, PANEL_X + 8.0f, PANEL_Y + 5.0f, 18.0f, 0xFFD060FFu, "Tracker", 7);
    }

    if (!panel_on) {
        return;
    }

    element = (wwhd_hud_element){
        .kind = WWHD_HUD_RECT, .anchor = WWHD_HUD_TOP_LEFT,
        .x = PANEL_X, .y = PANEL_Y, .w = PANEL_W, .h = LINE_H * (float)line_count + 12.0f,
        .thickness = 1, .u1 = 1, .v1 = 1, .rgba = 0x000000B4u
    };
    wwhd_hud_emit(list, &element);

    for (i = 0; i < line_count; i++) {
        unsigned int len = 0;

        while (lines[i][len]) {
            len++;
        }
        draw_text(list, PANEL_X + 10.0f, PANEL_Y + 8.0f + LINE_H * (float)i, TEXT_SIZE, line_color[i], lines[i], len);
    }
}

void hud_register(void) {
    static int touch_registered;

    if (!touch_registered) {
        touch_registered = wwhd_touch_register(on_touch_event);
    }
    wwhd_hud_register(draw_panel, WWHD_HUD_TV);
}

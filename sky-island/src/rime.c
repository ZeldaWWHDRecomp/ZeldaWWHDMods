/* The Rime Boomerang: the game's Boomerang with frost, while its frost mode is on: owning the mod item "rime-boomerang"
 * ("mode_of": the Boomerang) unlocks the mode, ZR while aiming switches it (the port's item modes).
 *
 *   freeze     every enemy it hits reacts as to an ice arrow (the ice bit 0x80000 in its attack type)
 *   rime-lock  a timed crystal switch it strikes stays on for `hold_seconds` (default 20)
 *   pave       over water, every 2 m of outward flight leaves an ice floe (at most 6 per throw)
 *   relay      a frozen enemy floating in water gets a floe under it
 *
 * The floe is the game's own magma rock (Obj_Magmarock, profile 0x2A, archive Kyjim), spawned with a
 * parameter word of our own and steered by hooks: its height comes from the water (fopAcM_getWaterY)
 * instead of the magma packet, it skips its first-time camera, and it starts cracking 2 s after Link
 * lands on it. Rocks of the game (ice arrows on lava) keep their own code: every hook checks the word.
 * Its ice texture is the mod's own (assets/floe_ice.png, manifest "actor_textures"), bound to each floe at create.
 *
 * Without a Boomerang in the save, owning the mod item gives the game's Boomerang (the real save).
 * USA addresses; the port maps them for EU and JP. Offsets come from the public HD decomp
 * (d_a_boomerang.h, d_cc_d.h, d_a_swhit0.h, d_a_obj_magmarock.h, c_damagereaction.h). */
#include "wwhd_guest.h"
#include "wwhd/functions.h"
#include "wwhd/bindings.h"
#include "wwhd/actor.h"
#include "wwhd/data.h"
#undef wwhd_item_give /* the game function of that name; this file uses the host's mod-item calls */

/* ---- game layout ---- */
#define AC_PARAMS 0xB0          /* fopAc_ac_c::mParameters */
#define AC_STATUS 0x2E0         /* actor_status (0x2000: carried) */
#define AC_POS 0x314            /* current.pos */
#define AC_ROOM 0x326           /* current.roomNo (s8) */
#define AC_ANGLE_Y 0x322        /* current.angle.y (s16): the facing */
#define PY_SIGHT_TOP (0x58E8 + 8) /* daPy_lk_c::mSightPacket (0x58E8) mLineTop: the aim's end */
#define AC_HOME 0x2EC           /* home.pos */
#define AC_OLD_Y 0x304          /* old.pos.y (old at 0x300) */
#define AC_HEALTH 0x3A1         /* health (s8) */
#define PC_ID 0x04              /* base_process_class::mBsPcId */
#define PC_NAME 0x08            /* mProcName (s16) */

#define B_RETURNING 0x2626C     /* daBoomerang_c::mIsReturning */
#define B_LOCK_COUNT 0x26271    /* daBoomerang_c::mLockCnt */
#define B_CPS 0x262C8           /* mCps (dCcD_Cps) */
#define B_AT_TYPE (B_CPS + 0x10) /* dCcD_GObjInf::mAtType */
#define AT_BOOMERANG 0x40u
#define AT_ICE 0x80000u         /* HD AT_TYPE_ICE_ARROW (d_a_bk_exec.cpp) */

#define SW_COLSPH 0x61C         /* daSwhit0_c::mColSph */
#define SW_STATE 0x749
#define SW_ONTIMER 0x74C        /* s16, logic frames */
#define SW_ON_TIMER_STATE 5     /* state ON_TIMER (actionOnTimer) */

#define MR_NAME 0x2A            /* Obj_Magmarock */
#define MR_HASRIDER 0x3B6
#define MR_TIMER 0x750
#define MR_UNUSED 0x758         /* free word: our dwell time (f32 seconds) */
#define MR_HOME (AC_HOME)
#define MR_GROUNDTRI 0x714      /* 9 floats */

#define ICE_ACTOR 0x000
#define ICE_MODE 0x00D
#define ICE_TIMER 0x00E
#define ICE_CYL 0x06C            /* enemyice_l::mCyl (dCcD_Cyl): the frozen block's collider */

#define MAGIC_MASK 0x00FFFF00u
#define MAGIC_PAVE 0x00F10E00u
#define MAGIC_RELAY 0x00F10F00u

#define ITEM_BOOMERANG 0x2D

WWHD_GAME_INFO_MEMBER(0x5AB4); /* play.mpMagmaPacket (moved in the JP build) */

static inline u32 rd32(u32 a) { return *(volatile u32*)a; }
static inline void wr32(u32 a, u32 v) { *(volatile u32*)a = v; }
static inline s16 rd16(u32 a) { return *(volatile s16*)a; }
static inline f32 rdf(u32 a) { return *(volatile f32*)a; }
static inline void wrf(u32 a, f32 v) { *(volatile f32*)a = v; }

/* ---- options ---- */
static int opt_read, opt_test, opt_grant, opt_pave, opt_relay, opt_lock, opt_freeze, opt_log;
static f32 opt_hold, opt_float, opt_spacing, opt_dwell;
static int opt_max, opt_testline, opt_tnbare, opt_tnhp, opt_give_switch;
static f32 opt_assist;
static int opt_heart_switch;
static int opt_snap, opt_snap_wide, opt_log_floes, opt_aim_line;
static char opt_give_mod[72], opt_give_stage[36];
static void options(void) {
    if (opt_read) return;
    opt_read = 1;
    opt_test = wwhd_config_bool("test_frost", 0);   /* frost without the item: test runs only */
    opt_grant = wwhd_config_bool("test_grant", 0);  /* give the mod item at the first step: test runs only */
    opt_freeze = wwhd_config_bool("freeze", 1);
    opt_lock = wwhd_config_bool("rime_lock", 1);
    opt_pave = wwhd_config_bool("pave", 1);
    opt_relay = wwhd_config_bool("relay", 1);
    opt_log = wwhd_config_bool("log", 0);
    opt_log_floes = wwhd_config_bool("log_floes", 0);
    opt_aim_line = wwhd_config_bool("floes_on_aim_line", 1);   /* floes on the aim line (0: under the boomerang, as before) */   /* test runs: each floe's place */
    opt_hold = (f32)wwhd_config_float("hold_seconds", 20.0);
    opt_float = (f32)wwhd_config_float("floe_height", 8.0);   /* floe origin above the water, units */
    opt_spacing = (f32)wwhd_config_float("floe_spacing", 200.0);
    opt_dwell = (f32)wwhd_config_float("crack_after", 2.0);
    opt_max = wwhd_config_int("floes_per_throw", 6);
    opt_testline = wwhd_config_bool("test_line", 0); /* D-pad down lays a straight line of floes ahead of Link */
    opt_tnbare = wwhd_config_bool("test_darknut_bare", 0); /* Darknuts shed armour and helmet at once: test runs only */
    opt_tnhp = wwhd_config_int("test_darknut_health", 0);  /* Darknuts' health capped at this (0: off, -1: 0): test runs only */
    /* where the dungeon gives the item: a mod stage ("package/stage") and one of its switches */
    {
        static char gs[112];
        const char* def = "sky-island/rime";   /* one package with the sky island (the user) */
        u32 n = wwhd_config_string("give_stage", gs, sizeof(gs));
        const char* src = n ? gs : def;
        u32 i = 0, j = 0;
        while (src[i] && src[i] != '/' && i + 1 < sizeof(opt_give_mod)) { opt_give_mod[i] = src[i]; i++; }
        opt_give_mod[i] = 0;
        if (src[i] == '/') { i++; while (src[i] && j + 1 < sizeof(opt_give_stage)) opt_give_stage[j++] = src[i++]; }
        opt_give_stage[j] = 0;
    }
    opt_give_switch = wwhd_config_int("give_switch", 43);
    opt_assist = (f32)wwhd_config_float("crystal_assist_cm", 40.0); /* near-pass assist for crystals, 0 = off */
    opt_snap = wwhd_config_bool("snap_last_floe", 1);   /* one more floe against the landing bank */
    opt_heart_switch = wwhd_config_int("boss_heart_switch", 255); /* the boss director: set when a heart is struck */
    opt_snap_wide = wwhd_config_bool("snap_wide", 1);  /* and one either side of it along the face */
}

/* ---- the item ---- */
static unsigned long long frost_step = ~0ull;
static int frost_now;
int rime_frost(void);
static int frost(void) {
    unsigned long long s = wwhd_logic_step();
    if (s != frost_step) {
        frost_step = s;
        options();
        frost_now = opt_test || wwhd_item_mode_is("rime-boomerang") > 0;   /* the Boomerang's frost mode is on (port item modes: ZR while aiming) */
    }
    return frost_now;
}
int rime_frost(void) { return frost(); }

static u32 spawn_floe(f32 x, f32 y, f32 z, s32 room, u32 magic);
static f32 water_y(const f32* p, int* ok);
static u32 test_prev;
static f32 sin_t(f32 x) { /* x in turns, any range: a short Taylor series after folding to -1/4..1/4 */
    x -= (f32)(int)x; if (x < 0) x += 1.0f;               /* 0..1 */
    if (x > 0.75f) x -= 1.0f; else if (x > 0.25f) x = 0.5f - x;
    f32 r = x * 6.2831853f, r2 = r * r;
    return r * (1.0f - r2 / 6.0f * (1.0f - r2 / 20.0f * (1.0f - r2 / 42.0f)));
}
/* ---- the dungeon gives the item: Link in the mod stage `give_stage` with its switch `give_switch` on ----
 * A stage's `give item:<id>` only gives the giving package's own items, and chests can't hold mod items yet, so the
 * mod gives its item itself. Which mod stage Link is in comes from wwhd_stage_actor_tag on an actor the stage placed
 * (the steps of its crystal switches and area switches, SW_C00, which run every step while their room is loaded; a
 * Rime ChuChu or Star Gyre notes it once, when first seen): seen in the last 2 steps means Link is there. So the room
 * that sets the switch needs an area switch or a crystal switch (the dungeon's R5 chest room has area switch 43). */
static unsigned long long give_seen_step;
static int give_here;
static int streq(const char* a, const char* b);
static int switch_on(int sw, s32 room);
typedef struct rime_tag rime_tag;
static s32 stage_tag(u32 actor, rime_tag* t);
static void note_stage_tag(const char* mod, const char* stage) {
    give_seen_step = wwhd_logic_step();
    give_here = opt_give_mod[0] && streq(mod, opt_give_mod) && streq(stage, opt_give_stage);
}
static void note_stage(u32 actor);
int rime_in_dungeon(void) { return give_here && wwhd_logic_step() <= give_seen_step + 2; }   /* lampwarden.c: the save's layout check */
void rime_stage_here(void) { give_seen_step = wwhd_logic_step(); give_here = 1; }      /* lampwarden.c, whose actor exists only in this dungeon: the area switch may be gone */
static int gave_dungeon;
int lampwarden_gives(void);          /* lampwarden.c: not before he is beaten (the place before his chest can be crossed in the fight) */
static void dungeon_give(u32 link) {
    if (gave_dungeon || !give_here || wwhd_logic_step() > give_seen_step + 2) return;
    if (opt_give_switch < 0 || opt_give_switch > 127) return;
    if (!switch_on(opt_give_switch, *(volatile s8*)(link + AC_ROOM)) || !lampwarden_gives()) return;
    if (wwhd_item_count("rime-boomerang") != 0) { gave_dungeon = 1; return; }   /* owned (or no item service) */
    s32 r = wwhd_item_give("rime-boomerang", 1);
    wwhd_log_int("rime: the dungeon gives the Rime Boomerang (stage switch on) -> count", r);
    gave_dungeon = 1;
}

/* Link's step: test grant, and the game's Boomerang for a player who has none (written to the real save). */
static int gave_native;
/* the boss (ophion.c, built into this mod): its actor and the R7 crystals */
void ophion_step(void);
void lampwarden_step(void);   /* the mini-boss (lampwarden.c): R5's actors */
void ophion_crystal_seen(u32 crystal);
int ophion_gem_hit(u32 crystal, u32 attack_type);
int rime_frost(void);
int rime_logging(void) { return opt_log; }
u32 rime_relay_floe(f32 x, f32 y, f32 z, s32 room) { return spawn_floe(x, y, z, room, MAGIC_RELAY); }

/* other mods' boss bodies (manifest "body": {"shared": true}, port #775): a frost throw that hits one of their hit
 * zones freezes it as it freezes the game's enemies (hold_seconds, the rime-lock's time: 20 s by default) */
static void rime_zone_event(const wwhd_actor_zone_event_v1* e) {
    if (!opt_freeze || !frost() || e->weapon != WWHD_WEAPON_BOOMERANG) return;
    u32 ok = wwhd_actor_freeze_shared(e->actor, opt_hold);
    if (opt_log) { wwhd_log_int("rime: frost throw on a shared body's zone, frozen", (int)ok); wwhd_log_int("  zone", (int)e->zone); }
}
static u32 zone_listening;

static u32 last_link;   /* Link's actor (daPy_lk_c), for the throw's aim line */
WWHD_HOOK(WWHD_ADDR_daPy_Execute, rime_link_step, (void* link)) {
    last_link = (u32)link;
    options();
    if (!zone_listening) zone_listening = 1 + (wwhd_actor_zone_listen(rime_zone_event) != 0);
    ophion_step();
    lampwarden_step();
    {   /* test option: the stage's big key at once (the boss-door run starts at the door) */
        static u32 bosskey_given;
        if (!bosskey_given && give_here && wwhd_logic_step() <= give_seen_step + 2 && wwhd_config_bool("test_boss_key", 0)) {
            u32 info = WWHD_GAME_DATA(0x101F84DC, u32);
            if (info) { wwhd_dSv_memBit_c_onDungeonItem(info + 0x20 + 0x778, 2); bosskey_given = 1; wwhd_log("rime: test: the stage's big key given"); }
        }
    }
    if (opt_grant && wwhd_item_count("rime-boomerang") <= 0) {
        s32 n = wwhd_item_count("rime-boomerang");
        if (n >= 0) {
            s32 r = wwhd_item_give("rime-boomerang", 1);
            wwhd_log_int("rime: test grant -> count", r);
        }
    }
    dungeon_give((u32)link);
    if (opt_testline) {
        wwhd_input_state in;
        wwhd_input_read(&in);
        if ((in.buttons & 0x0100) && !(test_prev & 0x0100)) {
            u32 l = (u32)link;
            const f32* p = (const f32*)(l + AC_POS);
            s16 yaw = rd16(l + 0x328 + 2);            /* shape_angle.y */
            f32 t = (f32)yaw / 65536.0f, fx = sin_t(t), fz = sin_t(t + 0.25f);
            int k;
            for (k = 0; k < 6; k++) {
                f32 q[3] = {p[0] + fx * (250.0f + 200.0f * k), p[1] + 100.0f, p[2] + fz * (250.0f + 200.0f * k)};
                int ok;
                f32 wy = water_y(q, &ok);
                if (ok) spawn_floe(q[0], wy, q[2], *(volatile s8*)(l + AC_ROOM), MAGIC_PAVE);
            }
            wwhd_log("rime: test line of floes");
        }
        test_prev = in.buttons;
    }
    if (wwhd_item_count("rime-boomerang") > 0 && !wwhd_checkItemGet(ITEM_BOOMERANG, 0)) {
        wwhd_execItemGet(ITEM_BOOMERANG);
        if (!gave_native) wwhd_log("rime: gave the game's Boomerang (no Boomerang in this save)");
        gave_native = 1;
    }
}

/* ---- freeze (opt-in) ----
 * The boomerang keeps its own attack type (0x40), so collision matching stays vanilla: nothing that only arrows
 * hit (Fire Mountain, Cyclos, eye switches, Beamos, Dexivine, Kalle Demos' shields, NPCs) sees it, and grass,
 * trees and the boomerang stun of other enemies are unchanged. Only while a FREEZABLE enemy runs its own step
 * (where its damage code reads the hitter's type) does the boomerang's type carry the ice-arrow bit, so that
 * enemy's own ice branch and the shared enemy_ice run, exactly as for an ice arrow. Restored on return.
 * The whitelist (USA addresses; each is the actor's step function that holds or calls its damage check):
 *   Bokoblin daBk_Execute 0209BD1C   Keese/Fire Keese daKi_Execute 0219AAE8   Moblin daMo2_Execute 021C9B1C
 *   Magtail daMt_Execute 021D87A0    Darknut daTn_Execute 024BD170 (bared parts, 60 frames)
 *   Kargaroc daBb_Execute 0205EA58   Gyorg daGyExecute 02169264
 * Left out on purpose (their damage code matches the type exactly, so the bit would only cost the stun):
 * ChuChu, Wizzrobe, ReDead, Floormaster, Peahat, Mothula, Boko Baba, Poe, Armos. */
static u32 boom;                     /* the boomerang seen last, and when */
static unsigned long long boom_step;
static int boom_live(void) { return boom && wwhd_logic_step() <= boom_step + 2; }
static u32 frozen_type_saved, frozen_depth;
static void freeze_on(void) {
    if (frozen_depth++ || !boom_live() || !frost() || !opt_freeze) return;
    u32 t = rd32(boom + B_AT_TYPE);
    frozen_type_saved = t | 0x80000000u; /* mark: restore needed */
    wr32(boom + B_AT_TYPE, t | AT_ICE);
}
static void freeze_off(void) {
    if (!frozen_depth || --frozen_depth) return;
    if (frozen_type_saved & 0x80000000u) {
        if (boom_live()) wr32(boom + B_AT_TYPE, frozen_type_saved & 0x7FFFFFFFu);
        frozen_type_saved = 0;
    }
}
#define FREEZABLE(addr, tag) \
    WWHD_HOOK(addr, rime_fz_on_##tag, (void* a)) { freeze_on(); } \
    WWHD_HOOK_RETURN(addr, rime_fz_off_##tag, (void* a)) { freeze_off(); }
FREEZABLE(0x0209BD1C, bk)
FREEZABLE(0x0219AAE8, ki)
FREEZABLE(0x021C9B1C, mo2)
FREEZABLE(0x021D87A0, mt)
/* Darknut: only parts whose armour is gone freeze (60 frames). With the test option `test_darknut_bare` every Darknut
 * sheds its body armour and helmet at its first steps, through the game's own detach (tn_class::m02DD, the flags a
 * strap cut from behind or a helmet strike sets; part_move then flies the piece off and clears the equipment bits). */
#define TN_PIECES 0x3EC          /* mRemainingEquipmentPieces: 1 body armour, 2 helmet, 4 shield */
#define TN_DETACH 0x3F5          /* m02DD: detach flags read by moveDetachedParts, cleared after it */
#define TN_PARTS 0x3F8           /* tn_p mParts[3], 0x4C each; +8 s8 state (0 attached, 1 detaching, 5 flying, -1 gone) */
static void darknut_bare(u32 a) {
    u8 p = *(volatile u8*)(a + TN_PIECES), f = 0;
    if ((p & 1) && *(volatile s8*)(a + TN_PARTS + 8) == 0) f |= 1;
    if ((p & 2) && *(volatile s8*)(a + TN_PARTS + 0x4C + 8) == 0) f |= 2;
    if (!f) return;
    *(volatile u8*)(a + TN_DETACH) |= f;
    if (opt_log) wwhd_log_hex("rime: test_darknut_bare: detach flags", f);
}
/* test option `test_darknut_health`: a Darknut's health is capped at that value, so one landed sword hit reaches the
 * game's own defeat path in a scripted run (its defeat switch, an enemies door) */
static void darknut_cap(u32 a) {   /* -1: 0 (the defeat on the game's next health check) */
    volatile s8* h = (volatile s8*)(a + AC_HEALTH);
    s8 cap = (s8)(opt_tnhp < 0 ? 0 : opt_tnhp);
    if (*h > cap) { *h = cap; if (opt_log) wwhd_log_int("rime: test_darknut_health: capped at", cap); }
}
WWHD_HOOK(0x024BD170, rime_fz_on_tn, (void* a)) { options(); if (opt_tnbare) darknut_bare((u32)a); if (opt_tnhp != 0) darknut_cap((u32)a); freeze_on(); }
void r5_darknut_step(u32 a);   /* lampwarden.c: R5's Darknut keeps off the water */
WWHD_HOOK_RETURN(0x024BD170, rime_fz_off_tn, (void* a)) { freeze_off(); r5_darknut_step((u32)a); }
FREEZABLE(0x0205EA58, bb)
FREEZABLE(0x02169264, gy)

/* ---- the dungeon's frost enemies: variants a mod stage places (wwhd_stage_actor_tag, PR #750) ----
 * Rime ChuChu ("chuchu", variant "rime") and Star Gyre ("peahat", variant "star_gyre"). Both damage codes compare
 * the attack type exactly and freeze only on exactly 0x80000 (the ice arrow), so during their step the frost
 * boomerang's type IS 0x80000 (not 0x80040). Older hosts without the tag query see no variants. */
struct rime_tag {
    u32 size, version, actor; s32 result, room; u32 appears_on_switch, wakes_on_switch; f32 leash_m;
    char kind[24], variant[24], id[36], stage[36], mod[72];
};
_Static_assert(sizeof(rime_tag) == 224, "wwhd_stage_actor_tag_v1 layout");
static s32 stage_tag(u32 actor, rime_tag* t) {
    t->size = sizeof(*t); t->version = 1; t->actor = actor; t->result = 0;
    if (wwhd_setting_get("mod-stage.actor-tag.v1", 8, t, sizeof(*t)) != sizeof(*t)) return -1;
    return t->result;
}
static int streq(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
enum { V_NONE = 0, V_RIME_CHU = 1, V_GYRE = 2 };
#define VARS 24
static struct { u32 id; u8 kind; u8 sw; u8 hidden; u8 statue; f32 leash; u32 attn; } vars[VARS]; /* attn: a hidden or frozen Gyre's flags */
static int var_next;
static int variant_of(u32 actor, u8* sw, f32* leash) {
    u32 id = rd32(actor + PC_ID);
    int i;
    for (i = 0; i < VARS; i++) if (vars[i].id == id) { *sw = vars[i].sw; *leash = vars[i].leash; return vars[i].kind; }
    static rime_tag t;   /* the query writes into the mod's own memory only (not the stack) */
    u8 k = V_NONE;
    s32 tr = stage_tag(actor, &t);
    if (opt_log) { wwhd_log_int("rime: stage actor tag result", tr); if (tr == 1) { wwhd_log(t.kind); wwhd_log(t.variant); } }
    if (tr == 1) {
        note_stage_tag(t.mod, t.stage);
        if (streq(t.kind, "chuchu") && streq(t.variant, "rime")) k = V_RIME_CHU;
        else if (streq(t.kind, "peahat") && streq(t.variant, "star_gyre")) k = V_GYRE;
    }
    i = var_next++ % VARS;
    vars[i].id = id; vars[i].kind = k; vars[i].hidden = 0; vars[i].statue = 0; vars[i].attn = 0;
    vars[i].sw = (u8)(k == V_GYRE ? t.appears_on_switch : 0xFF);
    vars[i].leash = k == V_GYRE ? t.leash_m : 0.0f;
    if (k && opt_log) { wwhd_log(k == V_RIME_CHU ? "rime: a Rime ChuChu" : "rime: a Star Gyre"); }
    *sw = vars[i].sw; *leash = vars[i].leash;
    return k;
}
static int var_slot(u32 actor) {
    u32 id = rd32(actor + PC_ID);
    int i;
    for (i = 0; i < VARS; i++) if (vars[i].id == id) return i;
    return -1;
}
static int is_variant(u32 actor, int kind) {
    u32 id = rd32(actor + PC_ID);
    int i;
    for (i = 0; i < VARS; i++) if (vars[i].id == id) return vars[i].kind == kind;
    return 0;
}
static u32 exact_saved;
static void exact_ice_on(void) {
    exact_saved = 0;
    if (!boom_live() || !frost() || !opt_freeze) return;
    u32 t = rd32(boom + B_AT_TYPE);
    exact_saved = t | 0x80000000u;
    wr32(boom + B_AT_TYPE, AT_ICE);
}
static void exact_ice_off(void) {
    if ((exact_saved & 0x80000000u) && boom_live()) wr32(boom + B_AT_TYPE, exact_saved & 0x7FFFFFFFu);
    exact_saved = 0;
}
static int switch_on(int sw, s32 room) {
    u32 info = WWHD_GAME_DATA(0x101F84DC, u32);
    if (sw >= 0xFF || !info) return 1;
    return wwhd_dSv_info_c_isSwitch(info + 0x20, sw, room) != 0;
}

static void note_stage(u32 actor) {
    if (give_seen_step == wwhd_logic_step() || gave_dungeon) return;
    static rime_tag t;
    if (stage_tag(actor, &t) == 1) note_stage_tag(t.mod, t.stage);
}
WWHD_HOOK(WWHD_ADDR_daSwc00_Execute, rime_area_switch_seen, (void* a)) { options(); note_stage((u32)a); }
/* ---- near-pass assist for crystal switches (frost only) ----
 * A frost boomerang whose flight (each step's segment, outward or back) passes within the crystal's own sphere
 * radius + crystal_assist_cm of its sphere counts as a hit: once per throw per crystal, and not for a crystal the
 * real collision already hit this throw. The hit goes through the crystal's own checkHit (rime_hit below), so its
 * own state machine sets the switch, plays the sound, and the rime-lock mark follows. */
#define SW_SPH_C (SW_COLSPH + 0x118)    /* dCcD_Sph::mSph (cM3dGSph): mCenter, then mRadius at +0xC */
#define SW_SPH_R (SW_SPH_C + 0x0C)
#define SW_HITTIMER 0x748
#define CRYSTALS 16
static struct { u32 sw, id; unsigned long long step; u8 struck, pending; f32 closest, at[3]; } crys[CRYSTALS];
static int crys_throw;              /* a throw is being measured */
static int crys_slot(u32 sw, int add) {
    u32 id = rd32(sw + PC_ID);
    unsigned long long st = wwhd_logic_step();
    int i, free_i = -1;
    for (i = 0; i < CRYSTALS; i++) {
        if (crys[i].sw && crys[i].id == id) { if (add) { crys[i].sw = sw; crys[i].step = st; } return i; }
        if (free_i < 0 && (!crys[i].sw || crys[i].step + 2 < st)) free_i = i;
    }
    if (!add || free_i < 0) return -1;
    crys[free_i].sw = sw; crys[free_i].id = id; crys[free_i].step = st;
    crys[free_i].struck = crys[free_i].pending = 0; crys[free_i].closest = 1.0e9f;
    return free_i;
}
static f32 sqrt_f(f32 d2) {
    if (d2 <= 0.0f) return 0.0f;
    f32 q = d2 > 1.0f ? d2 : 1.0f;
    int k;
    for (k = 0; k < 12; k++) q = (d2 / q + q) * 0.5f;
    return q;
}
static void crys_throw_end(void) {
    int i;
    if (!crys_throw) return;
    crys_throw = 0;
    for (i = 0; i < CRYSTALS; i++) {
        if (!crys[i].sw) continue;
        if (opt_log && crys[i].closest < 1.0e8f) {
            wwhd_log_int("rime: crystal closest pass this throw (cm from its sphere), crystal", (int)crys[i].id);
            wwhd_log_float("  cm", crys[i].closest);
            u32 sw = crys[i].sw;
            wwhd_log_float("  sphere x", rdf(sw + SW_SPH_C)); wwhd_log_float("  sphere y", rdf(sw + SW_SPH_C + 4));
            wwhd_log_float("  sphere z", rdf(sw + SW_SPH_C + 8)); wwhd_log_float("  sphere r", rdf(sw + SW_SPH_R));
            wwhd_log_float("  closest at x", crys[i].at[0]); wwhd_log_float("  closest at y", crys[i].at[1]);
            wwhd_log_float("  closest at z", crys[i].at[2]);
        }
        crys[i].struck = 0; crys[i].pending = 0; crys[i].closest = 1.0e9f;
    }
}
static void crys_segment(const f32* a, const f32* b) {
    unsigned long long st = wwhd_logic_step();
    int i;
    for (i = 0; i < CRYSTALS; i++) {
        u32 sw = crys[i].sw;
        if (!sw || crys[i].step + 2 < st) continue;
        f32 c[3] = {rdf(sw + SW_SPH_C), rdf(sw + SW_SPH_C + 4), rdf(sw + SW_SPH_C + 8)};
        f32 r = rdf(sw + SW_SPH_R);
        if (c[0] == 0.0f && c[1] == 0.0f && c[2] == 0.0f) { c[0] = rdf(sw + AC_POS); c[1] = rdf(sw + AC_POS + 4) + 60.0f; c[2] = rdf(sw + AC_POS + 8); }
        if (!(r > 0.0f && r < 1000.0f)) r = 60.0f;
        f32 d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, w[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        f32 dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2], t = 0.0f;
        if (dd > 1.0e-6f) { t = (w[0] * d[0] + w[1] * d[1] + w[2] * d[2]) / dd; if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f; }
        f32 e[3] = {w[0] - t * d[0], w[1] - t * d[1], w[2] - t * d[2]};
        f32 gap = sqrt_f(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]) - r;     /* from the sphere's surface */
        if (gap < crys[i].closest) {
            crys[i].closest = gap;
            crys[i].at[0] = a[0] + t * d[0]; crys[i].at[1] = a[1] + t * d[1]; crys[i].at[2] = a[2] + t * d[2];
        }
        if (gap <= opt_assist && !crys[i].struck) {
            crys[i].struck = 1; crys[i].pending = 1;
            if (opt_log) { wwhd_log_int("rime: crystal near pass (assist), crystal", (int)crys[i].id); wwhd_log_float("  cm from its sphere", gap); }
        }
    }
}
WWHD_HOOK(WWHD_ADDR_daSwhit0_Execute, rime_crystal_seen, (void* a)) {
    options(); note_stage((u32)a); crys_slot((u32)a, 1); ophion_crystal_seen((u32)a);
    if (crys_throw && !boom_live()) crys_throw_end();
}

/* Rime ChuChu: frozen for 30 s, and the ice holds: no shatter on set-down, a throw or a water landing */
WWHD_HOOK(0x0210DD3C, rime_chu_on, (u8* a)) {
    u8 sw; f32 leash;
    if (variant_of((u32)a, &sw, &leash) == V_RIME_CHU) exact_ice_on();
}
void r3_chuchu_step(u32 a);   /* lampwarden.c: R3's ChuChus never stay out of reach */
WWHD_HOOK_RETURN(0x0210DD3C, rime_chu_off, (u8* a)) { exact_ice_off(); r3_chuchu_step((u32)a); }

/* Star Gyre: only the frost boomerang hurts it (it freezes for 20 s); every other hit, and the plain boomerang's
 * stun, glances off. It keeps within leash_m of home, and stays hidden and still until its appears_on_switch. */
#define PH_BODYSPH 0x728
#define PH_TGCYL 0x984            /* daPH: mTgCyl */
#define CC_TG_SPRM 0x18           /* a collider's TG flags (bit 0: set) */
static int is_statue(u32 id);
#define AC_ATTN_FLAGS 0x39C        /* attention_info.flags (attention_info 0x388 + 0x14); the Peahat's is LOCKON_BATTLE */
/* Up and down: a Star Gyre stays within GY_H of its place, and lets Link be when he is out of that reach.
 * - ph_fly_move (the Peahat's mAction 0): mMode 1 hovers and looks for Link (within notice_m and notice_height_m of where it is now), 2 flies at him, 3 and 4 dive. mActionTimer > 0 in mode 1: it doesn't look.
 * - Link is in reach while his height is between GY_DOWN below and GY_UP above its place: it hovers 1.5 m over him.
 * - Out of reach: from mode 2 (a dive ends by itself) back to hovering, it doesn't look, and it glides home: first back over its place, then up or down, eased at both ends.
 * - Near the limit its climb is slowed to nothing over the last 1.5 m, so it never strikes an edge. Frozen, thrown, knocked or without its propeller the game moves it; the glide begins when it flies again. */
#define PH_ACTION 0x45B
#define PH_MODE 0x462
#define PH_TIMER 0x480
#define GY_H 600.0f
#define GY_UP 450.0f
#define GY_DOWN 600.0f
static void gyre_height(u32 x, f32 y0) {
    volatile f32* p = (volatile f32*)(x + AC_POS); const f32* h = (const f32*)(x + AC_HOME); volatile s16 *mode = (volatile s16*)(x + PH_MODE), *timer = (volatile s16*)(x + PH_TIMER);
    f32 off = p[1] - h[1], ly, dx, dz, d, lim, s; int far;
    if (*(volatile u8*)(x + PH_ACTION) != 0 || !last_link) return;
    ly = rdf(last_link + AC_POS + 4) - h[1]; far = ly > GY_UP || ly < -GY_DOWN;
    s = p[1] - y0;                                              /* this step's climb, slowed near the limit; outside it only the way back is free */
    if ((s > 0 && off > GY_H - 150.0f) || (s < 0 && off < 150.0f - GY_H)) { lim = (GY_H - (off > 0 ? off : -off)) / 150.0f; if (lim < 0) lim = 0; if (lim > 1.0f) lim = 1.0f; p[1] = y0 + s * lim; off = p[1] - h[1]; }
    { static u32 who[8]; static f32 v[8]; int i; f32 want; for (i = 0; i < 7 && who[i] && who[i] != x; i++) {} if (who[i] != x) { who[i] = x; v[i] = 0; } if (!far) v[i] = 0;
    if (!far) return;
    if (*mode == 2) { *mode = 1; if (opt_log) wwhd_log_int("rime: a Star Gyre lets Link be, its height over its place", (s32)off); }
    if (*mode != 1) return;
    if (*timer < 5) *timer = 5;
    dx = h[0] - p[0]; dz = h[2] - p[2]; d = dx * dx + dz * dz;
    if (d > 60.0f * 60.0f) { f32 q = d > 100.0f ? d / 100.0f : 100.0f; int k; for (k = 0; k < 8; k++) q = (d / q + q) * 0.5f; s = q * 0.03f; if (s > 6.0f) s = 6.0f; p[0] += dx * s / q; p[2] += dz * s / q; if (q > 300.0f) return; }   /* back over its place first */
    /* the glide's speed: starts and ends softly, at most 7 a step (2 m a second) */
      want = -off * 0.03f; if (want > 7.0f) want = 7.0f; if (want < -7.0f) want = -7.0f; v[i] += want > v[i] + 0.25f ? 0.25f : want < v[i] - 0.25f ? -0.25f : want - v[i]; p[1] += v[i]; }
}
WWHD_GAME_ORIGINAL(0x023CC070, s32, ph_execute_original, (u8* a));
WWHD_REPLACE(0x023CC070, s32, rime_gyre_execute, (u8* a)) {
    u32 x = (u32)a;
    u8 sw; f32 leash;
    if (variant_of(x, &sw, &leash) != V_GYRE) return ph_execute_original(a);
    int vs = var_slot(x);
    if (!switch_on(sw, *(volatile s8*)(x + AC_HOME + 0x12))) {
        /* hidden: no step (so its colliders are not registered: the Peahat sets them in its step), and no lock-on */
        if (vs >= 0 && !vars[vs].hidden) {
            vars[vs].attn = rd32(x + AC_ATTN_FLAGS); vars[vs].hidden = 1;
            if (opt_log) wwhd_log_hex("rime: Star Gyre hidden, attention flags were", vars[vs].attn);
        }
        wr32(x + AC_ATTN_FLAGS, 0);
        return 1;
    }
    if (vs >= 0 && vars[vs].hidden) {
        vars[vs].hidden = 0;
        wr32(x + AC_ATTN_FLAGS, vars[vs].attn);
        if (opt_log) wwhd_log_hex("rime: Star Gyre appears, attention flags", vars[vs].attn);
    }
    u32 sph = x + PH_BODYSPH;
    if (wwhd_dCcD_GObjInf_ChkTgHit((void*)sph)) {
        u32 obj = wwhd_dCcD_GObjInf_GetTgHitObj((void*)sph);
        int frost_hit = obj && boom_live() && obj == boom + B_CPS && frost() && opt_freeze;
        if (!frost_hit) wwhd_dCcD_GObjInf_ClrTgHit((void*)sph);
    }
    exact_ice_on();
    f32 gy_y0 = rdf(x + AC_POS + 4);
    s32 r = ph_execute_original(a);
    exact_ice_off();
    if (leash > 0.0f && !is_statue(rd32(x + PC_ID))) gyre_height(x, gy_y0);
    if (vs >= 0 && is_statue(rd32(x + PC_ID))) {   /* a frozen Star Gyre is a platform: attacks pass by it and the
                                                       * aim's target cursor leaves it (the throw went to it) */
        wr32(x + PH_BODYSPH + CC_TG_SPRM, rd32(x + PH_BODYSPH + CC_TG_SPRM) & ~1u);
        wr32(x + PH_TGCYL + CC_TG_SPRM, rd32(x + PH_TGCYL + CC_TG_SPRM) & ~1u);
        if (!vars[vs].statue) { vars[vs].statue = 1; vars[vs].attn = rd32(x + AC_ATTN_FLAGS); if (opt_log) wwhd_log("rime: a frozen Star Gyre: no target while frozen"); }
        wr32(x + AC_ATTN_FLAGS, 0);
    } else if (vs >= 0 && vars[vs].statue) { vars[vs].statue = 0; wr32(x + AC_ATTN_FLAGS, vars[vs].attn); }
    if (leash > 0.0f) {
        f32* p = (f32*)(x + AC_POS);
        const f32* h = (const f32*)(x + AC_HOME);
        f32 dx = p[0] - h[0], dz = p[2] - h[2], d2 = dx * dx + dz * dz, lim = leash * 100.0f;
        if (d2 > lim * lim) {
            f32 q = d2 > lim ? d2 / lim : lim;         /* sqrt(d2) by Newton steps */
            int k;
            for (k = 0; k < 6; k++) q = (d2 / q + q) * 0.5f;
            p[0] = h[0] + dx * lim / q; p[2] = h[2] + dz * lim / q;
        }
    }
    return r;
}
WWHD_GAME_ORIGINAL(0x023C9994, s32, ph_draw_original, (u8* a));
WWHD_REPLACE(0x023C9994, s32, rime_gyre_draw, (u8* a)) {
    u32 x = (u32)a;
    if (is_variant(x, V_GYRE)) {
        u8 sw; f32 leash;
        variant_of(x, &sw, &leash);
        if (!switch_on(sw, *(volatile s8*)(x + AC_HOME + 0x12))) return 1;
    }
    return ph_draw_original(a);
}

static u32 logged_type;
WWHD_HOOK(WWHD_ADDR_boomerangProcMove, rime_boom_seen, (u8* b)) {
    u32 a = (u32)b + B_AT_TYPE, t = rd32(a);
    boom = (u32)b; boom_step = wwhd_logic_step();
    if (opt_log && t != logged_type) { logged_type = t; wwhd_log_hex("rime: boomerang at type", t); }
    if (t & AT_ICE) wr32(a, t & ~AT_ICE); /* never outside a freezable enemy's step */
}

int rime_boom_at(f32 p[3]) { if (!boom || boom_step + 2 < wwhd_logic_step()) return 0; p[0] = *(volatile f32*)(boom + 0x314); p[1] = *(volatile f32*)(boom + 0x318); p[2] = *(volatile f32*)(boom + 0x31C); return 1; }   /* lampwarden.c: the flickering lamp */

/* ---- floes: the magma rock on water ---- */
static f32 water_y(const f32* p, int* ok) {
    f32 y = -1.0e9f;
    *ok = wwhd_fopAcM_getWaterY((u32)p, (u32)&y) != 0;
    return y;
}
static f32 ground_y(const f32* p) {
    f32 q[3] = {p[0], p[1], p[2]};
    return wwhd_Grass_CheckGroundY((u32)q);
}
static int is_floe(u32 rock) { u32 m = rd32(rock + AC_PARAMS) & MAGIC_MASK; return m == MAGIC_PAVE || m == MAGIC_RELAY; }

static u32 spawn_floe(f32 x, f32 y, f32 z, s32 room, u32 magic) {
    f32 p[3] = {x, y, z};
    u32 id = wwhd_fopAcM_create(MR_NAME, magic, (u32)p, room, 0, 0, (u32)-1, 0);
    if (opt_log) { wwhd_log_hex("rime: floe", id); wwhd_log_float("  x", x); wwhd_log_float("  y", y); wwhd_log_float("  z", z); }
    return id;
}

/* the floes that carry the ice textures (by process id), so the fog tint stays off them */
#define TEXTURED 32
static u32 textured_id[TEXTURED];
static int textured_next;
static void floe_textured_set(u32 rock, int yes) {
    u32 id = rd32(rock + PC_ID);
    int i;
    for (i = 0; i < TEXTURED; i++) if (textured_id[i] == id) { if (!yes) textured_id[i] = 0; return; }
    if (yes) textured_id[textured_next++ % TEXTURED] = id;
}
static int floe_textured(u32 rock) {
    u32 id = rd32(rock + PC_ID);
    int i;
    for (i = 0; i < TEXTURED; i++) if (textured_id[i] == id) return 1;
    return 0;
}

/* create: the rock waits for a magma packet; a floe needs none. Lend a dummy for the call. */
static u32 dummy_packet[64];
WWHD_GAME_ORIGINAL(0x0236E964, s32, magmarock_create_original, (u8* rock));
WWHD_REPLACE(0x0236E964, s32, rime_rock_create, (u8* rock)) {
    if (!is_floe((u32)rock)) return magmarock_create_original(rock);
    u32 slot = (u32)wwhd_play_get() + WWHD_GAME_INFO_OFFSET(0x5AB4);
    u32 saved = rd32(slot);
    if (!saved) wr32(slot, (u32)dummy_packet);
    s32 r = magmarock_create_original(rock);
    if (!saved) wr32(slot, 0);
    /* the ice on this floe only (manifest "actor_textures"), in the create that built the model, before the rock's
     * first draw: the base colour (_a0), and a pale blue second texture (_a1) in place of the lava glow the rock's
     * material adds. If either is refused (an older host, say) the floe keeps the pale fog tint below. */
    if (r == 4) {
        s32 t = wwhd_actor_texture_bind((u32)rock, "floe-ice");
        s32 u = wwhd_actor_texture_bind((u32)rock, "floe-ice-a1");
        floe_textured_set((u32)rock, t == 1 && u == 1);
        if (opt_log) { wwhd_log_int("rime: floe texture", t); wwhd_log_int("rime: floe texture _a1", u); }
    }
    return r;
}

/* the height: the water's, flat */
WWHD_GAME_ORIGINAL(0x0236DD08, void, magmarock_ground_original, (u8* rock));
WWHD_REPLACE(0x0236DD08, void, rime_rock_ground, (u8* rock)) {
    u32 a = (u32)rock;
    if (!is_floe(a)) { magmarock_ground_original(rock); return; }
    int ok;
    f32 wy = water_y((const f32*)(a + AC_POS), &ok);
    wrf(MR_HOME + a + 0, rdf(a + AC_POS + 0));
    wrf(MR_HOME + a + 8, rdf(a + AC_POS + 8));
    if (ok) wrf(MR_HOME + a + 4, wy + opt_float);
}

/* no first-time magma camera for floes */
WWHD_GAME_ORIGINAL(0x0236DEC4, void, magmarock_demo_original, (u8* rock));
WWHD_REPLACE(0x0236DEC4, void, rime_rock_demo, (u8* rock)) {
    if (!is_floe((u32)rock)) magmarock_demo_original(rock);
}

/* the float: a relay floe lasts 20 s */
WWHD_HOOK_RETURN(0x0236E710, rime_rock_wait_init, (u8* rock)) {
    u32 a = (u32)rock;
    if ((rd32(a + AC_PARAMS) & MAGIC_MASK) == MAGIC_RELAY) wr32(a + MR_TIMER, 600);
}

/* the colour animation (BRK) of a textured floe stays past its glow (frame 40): the rock's lava glow, which the
 * material adds through its second texture, would flare and fade over the ice. Only the floe's own frame (+0x740). */
#define MR_BRKFRAME 0x740
WWHD_HOOK_RETURN(0x0236E268, rime_rock_anim, (u8* rock)) {
    u32 a = (u32)rock;
    if (is_floe(a)) {      /* after a loaded full state the host has forgotten the ice's textures: the floes showed the brown rock (Ophion's run sl1) */
        static u32 seen_id[TEXTURED]; static unsigned long long seen_at[TEXTURED]; static u32 next; u32 id = rd32(a + PC_ID), i; unsigned long long ep = wwhd_hud_epoch();
        for (i = 0; i < TEXTURED && seen_id[i] != id; i++) {}
        if (i == TEXTURED) { i = next++ % TEXTURED; seen_id[i] = id; seen_at[i] = ep; }
        else if (seen_at[i] != ep) { s32 t = wwhd_actor_texture_bind(a, "floe-ice"), u = wwhd_actor_texture_bind(a, "floe-ice-a1"); seen_at[i] = ep; floe_textured_set(a, t == 1 && u == 1); if (opt_log) wwhd_log_int("rime: floe texture again after a load", t + u); }
    }
    if (is_floe(a) && floe_textured(a)) wrf(a + MR_BRKFRAME, 40.0f);
}

/* under load: crack `crack_after` s after Link lands (the wait proc runs only while floating); a floe within
 * STATUE_HOLD_R of a frozen Star Gyre (its relay floe and the pave floes beside it) holds while the statue lasts */
#define STATUE_HOLD_R 300.0f
static int statue_near(f32 x, f32 z, f32 r);
u32 rime_floes_hold;        /* Ophion's opening: until this logic step no floe cracks under Link (ophion.c) */
WWHD_HOOK(0x0236E800, rime_rock_wait, (u8* rock)) {
    u32 a = (u32)rock;
    if (is_floe(a) && wwhd_logic_step() < rime_floes_hold && rd32(a + MR_TIMER) < 90) wr32(a + MR_TIMER, 90);      /* Ophion's opening: the older floes stay too */
    if (!is_floe(a) || !*(volatile u8*)(a + MR_HASRIDER)) return;
    f32 t = rdf(a + MR_UNUSED);
    if (!(t >= 0.0f && t < 1000.0f)) t = 0.0f;
    if (wwhd_logic_step() >= rime_floes_hold && !statue_near(rdf(a + AC_POS), rdf(a + AC_POS + 8), STATUE_HOLD_R)) t += (f32)wwhd_logic_dt();   /* by a statue: it holds */
    wrf(a + MR_UNUSED, t);
    f32 limit = (rd32(a + AC_PARAMS) & MAGIC_MASK) == MAGIC_RELAY ? 4.0f : opt_dwell;
    if (t >= limit) { wr32(a + MR_TIMER, 0); if (opt_log) { wwhd_log("rime: floe cracks under Link"); wwhd_log_int("  x", (int)rdf(a + AC_POS)); wwhd_log_int("  z", (int)rdf(a + AC_POS + 8)); } }
}

/* the look, set in the floe's own light record (tevStr) just before its model takes the light. A floe with the ice
 * textures gets a cool white light instead of the lava's warm one. A floe the host could not texture (an older port)
 * is tinted instead, as the game's frozen statues are by enemy_ice: a pale blue fog. */
#define TEV 0x110                /* fopAc_ac_c::tevStr */
#define TEV_LIGHT_COLOR 0x18     /* mLightInfo.mColor (GXColor) */
#define TEV_C0 0x90              /* GXColorS10 mColorC0 (ambient) */
#define TEV_K0 0x98              /* GXColor mColorK0 */
#define TEV_HD_LIGHT_COLOR 0xD8  /* mHdLightInfo.mColor */
#define TEV_FOG 0xA0             /* GXColorS10 mFogColor */
#define TEV_FOG_START 0xA8
#define TEV_FOG_END 0xAC
WWHD_HOOK(0x02562F5C, rime_floe_tint, (void* env, void* model, u8* tev)) {
    u32 actor = (u32)tev - TEV;
    if ((u32)tev < 0x10000000u + TEV || rd16(actor + PC_NAME) != MR_NAME || !is_floe(actor)) return;
    if (floe_textured(actor)) {                 /* ice is lit pale and cool, not by the lava's warm light */
        u32 t = (u32)tev;
        volatile s16* c0 = (volatile s16*)(t + TEV_C0);
        c0[0] = 200; c0[1] = 215; c0[2] = 230;
        wr32(t + TEV_LIGHT_COLOR, 0xFFFFFFFFu);
        wr32(t + TEV_HD_LIGHT_COLOR, 0xFFFFFFFFu);
        wr32(t + TEV_K0, 0xFFFFFFFFu);
        return;
    }
    volatile s16* fog = (volatile s16*)((u32)tev + TEV_FOG);
    fog[0] = 200; fog[1] = 232; fog[2] = 255; fog[3] = 255;
    wrf((u32)tev + TEV_FOG_START, 0.0f);
    wrf((u32)tev + TEV_FOG_END, 900.0f);
}

/* ---- pave: floes under the outward flight ---- */
static unsigned long long pave_step;
static u32 pave_actor;
static int pave_count;
static f32 pave_last[3];
/* ---- snap the last floe against the landing ----
 * Floes fall every 2 m of flight, so the last one rarely touches the far bank, and Link jumps into the gap. When the
 * outward flight leaves the water for land (land under it, or the boomerang turns back at a face: a level throw hits
 * a bank higher than its flight), one more floe goes 0.7 m back from the bank's edge, so it runs into the face.
 * Land = ground at least 0.4 m above the last water (a floe's top is below that). Once per throw, not counted
 * against floes_per_throw, and not within 0.4 m of a floe this throw already laid. */
#define SNAP_BACK 70.0f   /* round 5: 120 -> 70: at 1.2 m back the floe's rim stopped about 0.5 m short of the face and Link fell in (F4, F5: runs xa1, f52) */
static int snap_have, snap_done, snap_was_ret, snap_n;
static f32 snap_w[3], snap_dir[2], snap_prev[3], snap_floes[8][2];
static int is_land(f32 x, f32 z, f32 wy) {
    f32 q[3] = {x, wy + 300.0f, z};
    return wwhd_Grass_CheckGroundY((u32)q) > wy + 40.0f;
}
static void snap_reset(void) { snap_have = snap_done = snap_was_ret = snap_n = 0; snap_dir[0] = snap_dir[1] = 0.0f; }
static void snap_note_floe(f32 x, f32 z) { if (snap_n < 8) { snap_floes[snap_n][0] = x; snap_floes[snap_n][1] = z; snap_n++; } }
/* water at a, land at b (both at the water height wy): bisect to the edge, then lay the floe SNAP_BACK before it */
static void snap_at(const f32* a, const f32* b, f32 wy, s32 room, const char* why) {
    f32 lo[2] = {a[0], a[2]}, hi[2] = {b[0], b[2]};
    int k;
    for (k = 0; k < 12; k++) {
        f32 m[2] = {(lo[0] + hi[0]) * 0.5f, (lo[1] + hi[1]) * 0.5f};
        if (is_land(m[0], m[1], wy)) { hi[0] = m[0]; hi[1] = m[1]; } else { lo[0] = m[0]; lo[1] = m[1]; }
    }
    f32 dx = hi[0] - a[0], dz = hi[1] - a[2], l = sqrt_f(dx * dx + dz * dz);
    if (l < 1.0f) { dx = snap_dir[0]; dz = snap_dir[1]; l = sqrt_f(dx * dx + dz * dz); }
    if (l < 1.0e-3f) { if (opt_log) wwhd_log("rime: snap skipped (no flight direction)"); return; }
    f32 c[3] = {hi[0] - dx / l * SNAP_BACK, wy, hi[1] - dz / l * SNAP_BACK};
    snap_done = 1;
    for (k = 0; k < snap_n; k++) {
        f32 ex = snap_floes[k][0] - c[0], ez = snap_floes[k][1] - c[2];
        if (ex * ex + ez * ez < 15.0f * 15.0f) {   /* r7fix dl2: 0.4 m (28 units) off left a gap Link fell in; round 5: 1.5 m let a floe 2.7 m from the edge count as "at the
                                                     * landing" (its rim 1.5 m short): Link fell into that gap */
            if (opt_log) { wwhd_log("rime: last floe already at the landing (no snap)"); wwhd_log_float("  its centre from the snap point (units)", sqrt_f(ex * ex + ez * ez)); }
            return;
        }
    }
    int okw;
    f32 wyc = water_y(c, &okw);
    if (!okw || is_land(c[0], c[2], wy)) {               /* the snap point must be open water */
        if (opt_log) { wwhd_log(okw ? "rime: snap skipped (land at the snap point)" : "rime: snap skipped (no water at the snap point)"); wwhd_log_float("  edge x", hi[0]); wwhd_log_float("  edge z", hi[1]); }
        return;
    }
    /* round 5: a floe either side of it along the face too (a 7 m wide landing: a run that drifts sideways still meets ice) */
    if (opt_snap_wide) {
        int side;
        for (side = -1; side <= 1; side += 2) {
            f32 q[3] = {c[0] + side * (-dz / l) * 200.0f, wy, c[2] + side * (dx / l) * 200.0f};
            int okq;
            f32 wq = water_y(q, &okq);
            if (okq && !is_land(q[0], q[2], wy) && spawn_floe(q[0], wq, q[2], room, MAGIC_PAVE) != (u32)-1) {
                if (opt_log) wwhd_log("rime: snap: a landing floe beside it");
                if (opt_log_floes) { wwhd_log_int("  at x", (int)q[0]); wwhd_log_int("  z", (int)q[2]); }
            } else if (opt_log_floes) { wwhd_log_int("rime: snap: no landing floe on side", side); wwhd_log_int("  water", okq); wwhd_log_int("  x", (int)q[0]); wwhd_log_int("  z", (int)q[2]); }
        }
    }
    if (spawn_floe(c[0], wyc, c[2], room, MAGIC_PAVE) == (u32)-1) { if (opt_log) wwhd_log("rime: snap skipped (the floe could not spawn)"); }
    else {
        wwhd_log(why);
        wwhd_log_float("  floe centre from the bank's edge (units)", SNAP_BACK);
        wwhd_log_float("  edge x", hi[0]); wwhd_log_float("  edge z", hi[1]);
        if (opt_log_floes) { wwhd_log_int("  floe x", (int)c[0]); wwhd_log_int("  floe z", (int)c[2]); }
    }
}
static void snap_step(u32 a, const f32* p, int fresh) {
    int ret = *(volatile u8*)(a + B_RETURNING) != 0;
    s32 room = *(volatile s8*)(a + AC_ROOM);
    if (fresh) { snap_reset(); snap_prev[0] = p[0]; snap_prev[1] = p[1]; snap_prev[2] = p[2]; }
    if (!snap_done && !ret) {
        f32 dx = p[0] - snap_prev[0], dz = p[2] - snap_prev[2];
        if (dx * dx + dz * dz > 1.0f) { snap_dir[0] = dx; snap_dir[1] = dz; }
        int ok;
        f32 wy = water_y(p, &ok);
        f32 ref = snap_have ? snap_w[1] : wy;
        if ((ok || snap_have) && !is_land(p[0], p[2], ref) && ok) {
            snap_have = 1; snap_w[0] = p[0]; snap_w[1] = wy; snap_w[2] = p[2];
        } else if (snap_have && is_land(p[0], p[2], snap_w[1])) {
            snap_at(snap_w, p, snap_w[1], room, "rime: last floe snapped to the landing (flight reached land)");
        }
    }
    if (!snap_done && ret && !snap_was_ret && snap_have) {
        /* turned back: look for the face ahead of the last water point, along the flight */
        f32 l = sqrt_f(snap_dir[0] * snap_dir[0] + snap_dir[1] * snap_dir[1]);
        if (l > 1.0e-3f) {
            f32 ux = snap_dir[0] / l, uz = snap_dir[1] / l, prev[3] = {snap_w[0], snap_w[1], snap_w[2]};
            int k;
            for (k = 1; k <= 25; k++) {
                f32 q[3] = {snap_w[0] + ux * 16.0f * k, snap_w[1], snap_w[2] + uz * 16.0f * k};
                if (is_land(q[0], q[2], snap_w[1])) {
                    snap_at(prev, q, snap_w[1], room, "rime: last floe snapped to the landing (boomerang turned at the face)");
                    break;
                }
                prev[0] = q[0]; prev[2] = q[2];
                if (k == 25 && opt_log) wwhd_log("rime: snap skipped (turned back with no land within 4 m)");
            }
        }
        snap_done = 1;
    }
    snap_was_ret = ret;
    snap_prev[0] = p[0]; snap_prev[1] = p[1]; snap_prev[2] = p[2];
}

static f32 seg_prev[3];
static f32 aim_o[2], aim_d[2];
static u32 pave_dbg;
static int aim_ok;
static f32 sine_f(f32 x) {   /* x in -pi .. 2.5 pi */
    while (x > 3.14159265f) x -= 6.2831853f;
    while (x < -3.14159265f) x += 6.2831853f;
    f32 x2 = x * x;
    return x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f * (1.0f - x2 / 110.0f)))));
}
WWHD_HOOK_RETURN(WWHD_ADDR_boomerangProcMove, rime_pave, (u8* b)) {
    u32 a = (u32)b;
    unsigned long long s = wwhd_logic_step();
    int fresh = a != pave_actor || s > pave_step + 2;
    if (fresh) { pave_actor = a; pave_count = 0; pave_last[1] = -1.0e9f; }
    pave_step = s;
    if (frost() && opt_lock && opt_assist > 0.0f) {      /* crystal near-pass assist: this step's flight segment */
        const f32* cp = (const f32*)(a + AC_POS);
        if (fresh) { crys_throw_end(); crys_throw = 1; seg_prev[0] = cp[0]; seg_prev[1] = cp[1]; seg_prev[2] = cp[2]; }
        crys_segment(seg_prev, cp);
        seg_prev[0] = cp[0]; seg_prev[1] = cp[1]; seg_prev[2] = cp[2];
    }
    /* The floes go on the throw's aim line, not under the boomerang itself: the game's boomerang leaves Link's
     * hand swinging out to his left and curves back onto the aim (lab run fl1: 4 m left of the line 5-7 m out),
     * so floes laid under it ran about 30-40 deg left of where Link aimed (R7, walkB B3). The line: from Link's
     * place at the throw along his facing (in aim mode he faces the reticle); each step the boomerang's place is
     * projected onto it. */
    if (fresh) {
        u32 l = last_link;
        pave_dbg = 0;
        /* a throw with locked targets (lodestars, a multi-target lock) flies to them: its floes follow the flight,
         * which the lock bends on purpose (F5's lodestar bend) */
        if (l && !*(volatile u8*)(a + B_LOCK_COUNT)) {
            s16 yaw = *(volatile s16*)(l + AC_ANGLE_Y);
            f32 ang = (f32)yaw * (3.14159265f / 32768.0f);
            aim_o[0] = *(volatile f32*)(l + AC_POS); aim_o[1] = *(volatile f32*)(l + AC_POS + 8);
            aim_d[0] = sine_f(ang); aim_d[1] = sine_f(ang + 1.5707963f);
            {   /* the aim's own direction: Link's sight line to its end (daPy_lk_c::mSightPacket mLineTop), where the
                 * reticle points; his facing only when it has none (the right stick turns the aim, not always him) */
                f32 tx = rdf(l + PY_SIGHT_TOP) - aim_o[0], tz = rdf(l + PY_SIGHT_TOP + 8) - aim_o[1], d2 = tx * tx + tz * tz;
                if (d2 > 100.0f * 100.0f && d2 < 1.0e8f) {
                    f32 d = d2, k; int i;
                    for (i = 0; i < 12; i++) d = (d2 / d + d) * 0.5f;
                    k = 1.0f / d; aim_d[0] = tx * k; aim_d[1] = tz * k;
                    if (opt_log) wwhd_log("rime: the aim line follows the sight");
                }
            }
            aim_ok = 1;
        } else aim_ok = 0;
        if (opt_log) wwhd_log_int("rime: throw floes on the aim line", aim_ok);
    }
    f32 pp[3];
    {
        const f32* bp = (const f32*)(a + AC_POS);
        pp[0] = bp[0]; pp[1] = bp[1]; pp[2] = bp[2];
        if (aim_ok && opt_aim_line) {
            f32 t = (bp[0] - aim_o[0]) * aim_d[0] + (bp[2] - aim_o[1]) * aim_d[1];
            if (t < 0) t = 0;
            pp[0] = aim_o[0] + aim_d[0] * t; pp[2] = aim_o[1] + aim_d[1] * t;
        }
    }
    if (opt_log && aim_ok && (pave_dbg++ % 4) == 0 && pave_dbg < 80) {   /* test log: the free throw's flight */
        int okd; f32 wyd = water_y(pp, &okd);
        wwhd_log_int("rime: flight x", (int)pp[0]); wwhd_log_int("  y", (int)pp[1]); wwhd_log_int("  z", (int)pp[2]);
        wwhd_log_int("  water", okd ? (int)wyd : -99999); wwhd_log_int("  ground", (int)ground_y(pp)); wwhd_log_int("  returning", *(volatile u8*)(a + B_RETURNING));
    }
    if (frost() && opt_pave && opt_snap) snap_step(a, pp, fresh);
    if (!frost() || !opt_pave || *(volatile u8*)(a + B_RETURNING) || pave_count >= opt_max) return;
    const f32* p = pp;
    if (pave_last[1] > -1.0e8f) {
        f32 dx = p[0] - pave_last[0], dz = p[2] - pave_last[2];
        if (dx * dx + dz * dz < opt_spacing * opt_spacing) return;
    }
    int ok;
    f32 wy = water_y(p, &ok);
    if (!ok || p[1] < wy || p[1] - wy > 600.0f) return;
    f32 gy = ground_y(p);
    if (gy > wy + 5.0f) return; /* land (or a floe) above the water here */
    pave_last[0] = p[0]; pave_last[1] = wy; pave_last[2] = p[2];
    if (spawn_floe(p[0], wy, p[2], *(volatile s8*)(a + AC_ROOM), MAGIC_PAVE) != (u32)-1) {
        pave_count++; snap_note_floe(p[0], p[2]);
        if (opt_log_floes) { wwhd_log_int("rime: pave floe at x", (int)p[0]); wwhd_log_int("  z", (int)p[2]); }
    }
}

/* ---- relay: a frozen enemy floating in water gets a floe ---- */
WWHD_HOOK(WWHD_ADDR_enemy_ice_020402C8, rime_chu_soft, (u32 ice)) {
    u32 actor = rd32(ice + ICE_ACTOR);
    if (!actor || *(volatile s8*)(ice + ICE_MODE) < 2 || !is_variant(actor, V_RIME_CHU)) return;
    f32 vy = rdf(ice + 0x018 + 4);
    if (vy < -35.0f) wrf(ice + 0x018 + 4, -35.0f);
    if (*(volatile s8*)(actor + AC_HEALTH) <= 0) *(volatile s8*)(actor + AC_HEALTH) = 1;
}
/* A freeze costs 4 health (enemy_ice); a Keese has less, and a frozen enemy at 0 shatters as soon as it lands,
 * in water too. The design wants frozen Keese to fall and float (the freeze teach and the relay), so while the
 * frost is owned a Keese keeps 1 health through the freeze; a hard landing on ground, a bomb, the hammer or a
 * fire arrow still shatters it. */
#define PROF_KEESE 215
WWHD_HOOK(WWHD_ADDR_enemy_ice_020402C8, rime_ice_start, (u32 ice)) {
    u32 actor = rd32(ice + ICE_ACTOR);
    s16 dur = rd16(ice + 0x004);
    if (!actor || *(volatile s8*)(ice + ICE_MODE) != 1 || dur <= 0) return;
    if (frost() && rd16(actor + PC_NAME) == PROF_KEESE && *(volatile s8*)(actor + AC_HEALTH) <= 4)
        *(volatile s8*)(actor + AC_HEALTH) = 5;
    if (is_variant(actor, V_RIME_CHU)) {               /* 30 s, and it survives the freeze's health cost */
        *(volatile s16*)(ice + 0x004) = 900;
        if (*(volatile s8*)(actor + AC_HEALTH) <= 4) *(volatile s8*)(actor + AC_HEALTH) = 5;
    } else if (is_variant(actor, V_GYRE)) {
        *(volatile s16*)(ice + 0x004) = 600;               /* 20 s */
        /* like the Keese: at 0 health a frozen Gyre shattered on the water too (out/gyre8); kept at 1, it floats
         * for its relay, and a landing on ground still shatters it (its defeat) */
        if (*(volatile s8*)(actor + AC_HEALTH) <= 4) *(volatile s8*)(actor + AC_HEALTH) = 5;
    }
    if (opt_log) {
        wwhd_log_int("rime: freeze starts, actor profile", rd16(actor + PC_NAME));
        wwhd_log_int("  frames", dur);
        wwhd_log_float("  x", rdf(actor + AC_POS)); wwhd_log_float("  z", rdf(actor + AC_POS + 8));
    }
}
#define RELAYS 8
static u32 relay_actor[RELAYS];
/* Frozen Star Gyres (statues) of the last steps: a relay platform then, not an enemy. The Boomerang's aim doesn't
 * lock onto one (from its relay floe it filled the view and took the throw, F5), and the floes round one don't
 * crack under Link (he takes his time over the next aim there). */
#define STATUES 8
static u32 statue_id[STATUES];
static f32 statue_pos[STATUES][2];
static unsigned long long statue_step[STATUES];
static void statue_note(u32 id, const f32* p) {
    int i, k = -1;
    unsigned long long s = wwhd_logic_step();
    for (i = 0; i < STATUES; i++) if (statue_id[i] == id) k = i;
    if (k < 0) for (i = 0; i < STATUES; i++) if (!statue_id[i] || s > statue_step[i] + 3) { k = i; break; }
    if (k < 0) return;
    statue_id[k] = id; statue_pos[k][0] = p[0]; statue_pos[k][1] = p[2]; statue_step[k] = s;
}
static int statue_live(int i) { return statue_id[i] && wwhd_logic_step() <= statue_step[i] + 3; }
static int is_statue(u32 id) { int i; for (i = 0; i < STATUES; i++) if (statue_live(i) && statue_id[i] == id) return 1; return 0; }
static int statue_near(f32 x, f32 z, f32 r) {
    int i;
    for (i = 0; i < STATUES; i++) if (statue_live(i)) {
        f32 dx = x - statue_pos[i][0], dz = z - statue_pos[i][1];
        if (dx * dx + dz * dz < r * r) return 1;
    }
    return 0;
}
/* daBoomerang_c::setLockActor(this, target, sound): a frozen Star Gyre is no lock target */
WWHD_GAME_ORIGINAL(0x020CC020, s32, lock_original, (u8* boom, u8* target, s32 sound));
WWHD_REPLACE(0x020CC020, s32, rime_lock_filter, (u8* boom, u8* target, s32 sound)) {
    if (target && is_statue(rd32((u32)target + PC_ID))) {
        static unsigned long long said;
        if (opt_log && wwhd_logic_step() > said + 30) { said = wwhd_logic_step(); wwhd_log("rime: the aim passes over a frozen Star Gyre (no lock)"); }
        return 0;
    }
    return lock_original(boom, target, sound);
}
WWHD_HOOK_RETURN(WWHD_ADDR_enemy_ice_020402C8, rime_relay, (u32 ice)) {
    u32 actor = rd32(ice + ICE_ACTOR);
    if (!actor) return;
    u32 id = rd32(actor + PC_ID);
    s8 mode = *(volatile s8*)(ice + ICE_MODE);
    s16 timer = rd16(ice + ICE_TIMER);
    int slot = -1, i;
    for (i = 0; i < RELAYS; i++) if (relay_actor[i] == id) slot = i;
    if (timer <= 0 || mode < 2) { if (slot >= 0) relay_actor[slot] = 0; return; }
    if (is_variant(actor, V_GYRE)) {
        statue_note(id, (const f32*)(actor + AC_POS));
        /* its ice block's cylinder (enemyice_l::mCyl, +0x6C): attacks pass by the statue (a thrown Boomerang hit it and
         * came back at once, F5's relay leg); it was just registered, the hits are judged later in the frame */
        wr32(ice + ICE_CYL + CC_TG_SPRM, rd32(ice + ICE_CYL + CC_TG_SPRM) & ~1u);
    }
    if (opt_log && (is_variant(actor, V_RIME_CHU) || is_variant(actor, V_GYRE)) && (timer % 30) == 0) {
        /* where the statue is (lift/throw/float tests) */
        int okw; f32 wyl = water_y((const f32*)(actor + AC_POS), &okw);
        wwhd_log_int(is_variant(actor, V_GYRE) ? "rime: Star Gyre statue, ice timer" : "rime: Rime ChuChu statue, ice timer", timer);
        if (okw) wwhd_log_float("  water y", wyl);
        wwhd_log_float("  x", rdf(actor + AC_POS)); wwhd_log_float("  y", rdf(actor + AC_POS + 4));
        wwhd_log_float("  z", rdf(actor + AC_POS + 8)); wwhd_log_int("  carried", (rd32(actor + AC_STATUS) & 0x2000) != 0);
    }
    if (slot >= 0 || !frost() || !opt_relay || timer < 30) return;
    if (rd32(actor + AC_STATUS) & 0x2000) return; /* carried */
    int ok;
    const f32* p = (const f32*)(actor + AC_POS);
    f32 wy = water_y(p, &ok);
    /* floating: near the surface and at rest (no height change since the last step), not a thrown statue flying
     * low over the water (out/rlift3 spawned one mid-flight). A frozen Star Gyre rests about 0.9 m above it (gyre10). */
    f32 dy = p[1] - rdf(actor + AC_OLD_Y);
    if (!ok || p[1] > wy + 100.0f || p[1] < wy - 200.0f || dy > 3.0f || dy < -3.0f) return;
    for (i = 0; i < RELAYS && relay_actor[i]; i++) ;
    if (i == RELAYS) return;
    if (spawn_floe(p[0], wy, p[2], *(volatile s8*)(actor + AC_ROOM), MAGIC_RELAY) != (u32)-1) {
        relay_actor[i] = id;
        wwhd_log("rime: relay floe under a frozen enemy");
    }
}

/* ---- rime-lock: a frost strike holds a timed crystal ---- */
#define LOCKS 8
static f32 clock_s;                 /* game seconds, advanced by the crystals' own steps */
static unsigned long long clock_step;
static u32 lock_id[LOCKS];
static f32 lock_until[LOCKS], lock_spark[LOCKS];
static f32 now(void) {
    unsigned long long s = wwhd_logic_step();
    if (s != clock_step) { clock_s += (f32)wwhd_logic_dt() * (f32)(u32)(s - clock_step > 4 ? 1 : s - clock_step); clock_step = s; }
    return clock_s;
}
static int lock_find(u32 id) {
    int i;
    for (i = 0; i < LOCKS; i++) if (lock_id[i] == id && lock_until[i] > now()) return i;
    return -1;
}
/* ---- the boss's hearts (BOSS.md, the Astrarium): a crystal whose manifest id starts with "heart" counts only the
 * sword. Boomerang hits and the near-pass assist are refused (the crystal stays off), so a pave or lock throw that
 * passes a heart never strikes it. When a heart is struck, the boss director turns on `boss_heart_switch` (option,
 * 255 = none) in the heart's room: the next phase (Star Gyres with that appears_on_switch, ...). */
#define AT_SWORD 0x2u
static int is_heart(u32 sw) {
    static rime_tag t;
    if (stage_tag(sw, &t) != 1) return 0;
    return t.id[0] == 'h' && t.id[1] == 'e' && t.id[2] == 'a' && t.id[3] == 'r' && t.id[4] == 't';
}
static void director_heart_struck(u32 sw) {
    s32 room = *(volatile s8*)(sw + AC_ROOM);
    u32 info = WWHD_GAME_DATA(0x101F84DC, u32);
    wwhd_log_int("rime: boss heart struck by the sword, room", (int)room);
    if (opt_heart_switch < 0xFF && info) {
        wwhd_dSv_info_c_onSwitch(info + 0x20, opt_heart_switch, room);
        wwhd_log_int("rime: boss director turns on switch", opt_heart_switch);
    }
}
static s32 heart_hit(u8* sw, s32 hit, int cs) {
    if (cs >= 0) crys[cs].pending = 0;                        /* never the near-pass assist */
    if (!hit) return 0;
    u32 obj = wwhd_dCcD_GObjInf_GetTgHitObj((void*)((u32)sw + SW_COLSPH));
    u32 type = obj ? rd32(obj + 0x10) : 0;
    wwhd_log_hex("rime: boss heart hit, attack type", type);
    if (!(type & AT_SWORD)) { wwhd_log("rime: boss heart refuses a hit that is not the sword"); return 0; }
    director_heart_struck((u32)sw);
    return hit;
}
WWHD_GAME_ORIGINAL(WWHD_ADDR_daSwhit0_c__checkHit, s32, swhit_checkhit_original, (u8* sw));
WWHD_REPLACE(WWHD_ADDR_daSwhit0_c__checkHit, s32, rime_hit, (u8* sw)) {
    s32 hit = swhit_checkhit_original(sw);
    int cs = crys_slot((u32)sw, 0);
    if (hit || (cs >= 0 && crys[cs].pending)) {   /* the boss's gem crystal (ophion.c): the director's, never on */
        u32 obj = hit ? wwhd_dCcD_GObjInf_GetTgHitObj((void*)((u32)sw + SW_COLSPH)) : 0;
        u32 type = obj ? rd32(obj + 0x10) : (hit ? 0u : AT_BOOMERANG);   /* the near-pass assist is a frost throw */
        if (ophion_gem_hit((u32)sw, type)) { if (cs >= 0) crys[cs].pending = 0; return 0; }
    }
    if ((hit || (cs >= 0 && crys[cs].pending)) && is_heart((u32)sw)) return heart_hit(sw, hit, cs);
    if (!hit && cs >= 0 && crys[cs].pending) {                 /* the near-pass assist: a hit for this crystal */
        crys[cs].pending = 0;
        if (!frost() || !opt_lock) return hit;
        *(volatile u8*)((u32)sw + SW_HITTIMER) = 8;               /* as the original does on a hit */
        hit = 1;
        if (opt_log) wwhd_log("rime: crystal struck by the near-pass assist");
    } else {
        if (!hit || !frost() || !opt_lock) return hit;
        u32 obj = wwhd_dCcD_GObjInf_GetTgHitObj((void*)((u32)sw + SW_COLSPH));
        if (!obj) return hit;
        u32 type = rd32(obj + 0x10);
        if (opt_log) wwhd_log_hex("rime: crystal hit, attack type", type);
        if (!(type & AT_BOOMERANG)) return hit;
        if (cs >= 0) { crys[cs].struck = 1; crys[cs].pending = 0; }   /* a real hit: no assist this throw */
    }
    u32 id = rd32((u32)sw + PC_ID);
    f32 t = now();
    int i = lock_find(id);
    /* already held for more than a second: a new throw's hit is ignored (the game's own hit on an "on" timed crystal
     * turned it off: a second throw at a held C8 closed D9 again, slice D run pq3). The first second is left alone:
     * the game reports one strike on several frames, and refusing those lost the hold itself (run fd5). */
    if (i >= 0 && t - (lock_until[i] - opt_hold) > 1.0f) {
        if (opt_log) wwhd_log("rime: a held crystal ignores the hit");
        return 0;
    }
    if (i < 0) for (i = 0; i < LOCKS && lock_id[i] && lock_until[i] > t; i++) ;
    if (i >= LOCKS) return hit;
    lock_id[i] = id; lock_until[i] = t + opt_hold; lock_spark[i] = t;
    wwhd_log_int("rime: rime-lock on a crystal, seconds", (int)opt_hold);
    return hit;
}
WWHD_HOOK(WWHD_ADDR_daSwhit0_c__actionOnTimer, rime_hold, (u8* sw)) {
    u32 a = (u32)sw;
    int i = lock_find(rd32(a + PC_ID));
    if (i < 0) return;
    if (rd16(a + SW_ONTIMER) < 2) *(volatile s16*)(a + SW_ONTIMER) = 2;
    f32 t = now();
    if (t >= lock_spark[i]) {
        lock_spark[i] = t + 1.5f;
        const f32* p = (const f32*)(a + AC_POS);
        wwhd_particle_at("auction-sparkle", p[0], p[1] + 60.0f, p[2], 1.0f, 255);
    }
    if (lock_until[i] - t < (f32)wwhd_logic_dt() * 1.5f) wwhd_log("rime: rime-lock ends");
}
/* ophion.c's lantern scene: this crystal is hit as by a near pass of the Boomerang (its own state machine does the rest); on 0: its lock ends, and
 * it goes out with its own timer */
void rime_light(u32 crystal, u32 on) {
    if (!crystal) return;
    if (on) { int cs = crys_slot(crystal, 1); if (cs >= 0) crys[cs].pending = 1; } else { int i = lock_find(rd32(crystal + PC_ID)); if (i >= 0) lock_until[i] = 0; }
}

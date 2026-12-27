#include "wwhd_guest.h"
#include "wwhd/actor.h"
#include "wwhd/animation.h"
#include "wwhd/data.h"
#include "wwhd/functions.h"
#include "wwhd/save.h"

/* updated code assisted with Claude, shout out to Claude for finding the bugs! */
/* Hero Mode is detected from the save: Link takes 3x damage there, 2x in normal mode */

#define ANIM_MULTIPLIER    2.0f
#define MOVE_MULTIPLIER    1.5f    /* set to 1.0f to turn off */
#define BOSS_ANIM_MULTIPLIER 1.0f  /* bosses keep normal speed */
#define MAX_STEP_MOVE      600.0f  /* bigger moves are treated as teleports */
#define TRACK_TURN_RATE    0x500   /* weapon swings follow Link; 0x100 = 1.4 degrees a step */
#define KICK_TURN_RATE     0x800   /* same, for the Bokoblin's jump kick */
#define TRACK_RANGE        600.0f  /* swings only follow Link this close */
#define DODGE_FRAMES       12.0f   /* a dodge counts from this long before the hit */
#define HOPS_ARE_DODGES    1       /* 1 = side hops and backflips work too, 0 = rolls only */
#define KICK_MAX_SPEED     35.0f   /* homing speed, units a frame (Link runs at about 17) */
#define KICK_HIT_RADIUS    45.0f   /* size of the foot that hits you; game: 25 */

/* Bokoblin AI. The comments give the game's own values. */
#define BK_NOTICE_DIST     1800.0f /* 1000 */
#define BK_SIGHT_FRONT     900.0f  /* 500  */
/* Idle time: how long enemies wait between attacks, in seconds. Set in the mod manager;
   this is the default. The waits below are for IDLE_BASE and grow and shrink with it. */
#define IDLE_DEFAULT       0.5f
#define IDLE_BASE          0.27f
#define BK_WAIT_MIN        10      /* 200  */
#define BK_WAIT_MAX        20      /* 500  */
#define BK_ATTACK_CHANCE   95.0f    /* 50   */
#define BK_ATTACK_WAIT     5       /* 35   */
#define BK_DIZZY_CAP       45      /* shortens boomerang stun; 100 = normal */
#define BK_VIEW_ANGLE      0x7FFF  /* sees all round; game: 0x6590 */
#define BK_COMBAT_WAIT     8       /* cap on pauses between attacks (game: 20-40) */
#define BK_BAIT_STEPS      10      /* length of a delayed sword swing */
/* Moblin, Darknut and Miniblin pauses. The comments give the game's own values. */
#define FOE_COMBAT_WAIT    8       /* 20-40: circling between attacks */
#define FOE_ATTACK_WAIT    5       /* time between attack chances */
#define FOE_LOOK_WAIT      5       /* pause after landing a hit */
#define PT_REACH           90.0f   /* how close a Miniblin steps in to stab */
#define PT_WINDUP          5       /* 10-19: Miniblin stab windup */
#define NEAR_LINK_RANGE    400.0f  /* no movement boost this close to Link */
#define SWING_STEP         14.0f   /* how fast a swinging enemy steps in, units a frame */

/* Stamina. A full wheel is 100. Set STAMINA_ON to 0 to turn it all off. */
#define STAMINA_ON         1
/* The four tiers: green (3-8 hearts), blue (9-14), red (15-19), gold (20) */
#define TIER_DELAY         {4.0f, 3.5f, 3.0f, 2.0f}      /* seconds before stamina starts to refill */
#define TIER_REFILL        {20.0f, 22.0f, 24.0f, 27.0f}  /* stamina a second after that */
#define TIER_TIRED_SPEED   {0.25f, 0.5f, 0.75f, 1.0f}    /* Link's speed while out of stamina */
#define OUT_SECONDS        10.0f   /* once it's empty: this long until everything works again */
#define COST_GROWTH        0.0f    /* extra cost with all 20 hearts; 0 = twice the stamina gives twice the moves */
#define BLOCK_GROWTH       0.0f    /* same, for blocks */
#define STAMINA_FIRST      100.0f  /* a full wheel with 3 hearts */
#define STAMINA_ALL_HEARTS 200.0f  /* with all 20 hearts; set in the mod manager, this is the default */
#define COST_BLOCK         45.0f   /* 2 blocks from full leave 10; a third disables the shield */
#define LAST_BLOCK_DISABLES 0      /* 1 = a block that empties the wheel disables the shield too */
#define BLOCK_NEGATES      0.5f    /* damage a block stops */
#define NUMB_SECONDS       15.0f   /* after your shield breaks */
#define PARRY_SECONDS      0.25f   /* raise the shield this soon before a hit to parry it */
#define UNBLOCKABLE_CHANCE 25      /* percent of enemy attacks */
#define WARNING_SECONDS    0.2f    /* how long an unblockable attack is held back */
#define WARNING_SHOWS      0.6f    /* how long its ! stays up, windup included */
#define WARNING_SOUND      0x834   /* the Forsaken Fortress searchlight alarm; 0 = silent */
#define COST_ROLL          20.0f   /* 5 dodges from full */
#define COST_HOP           20.0f   /* side hop, backflip */
#define COST_SWORD         10.0f   /* 10 swings from full: two combos and 2 more */
#define COST_JUMP_ATTACK   33.4f   /* 3 from full */
#define COST_SPIN          50.0f   /* 2 from full */
#define WHEEL_GROWTH       0.5f    /* how much bigger the wheel gets with every heart: half as big again */
#define MILESTONE_SOUND    0x80000002 /* Link holding up what he found in a chest; 0 = silent */
#define DEATH_RUPEES       25      /* lost when Link dies */
#define FEINT_CHANCE       20      /* percent of attacks that are held back to throw off your timing */
#define FEINT_SECONDS      0.3f
#define HAMMER_SHARE       0.95f   /* of the whole wheel, whatever its size: one swing leaves a sliver */
#define COST_HEAVY_WEAPON  15.0f   /* weapons picked up from enemies */
#define COST_THROW         8.0f    /* pots, rocks */
#define COST_BOMB          15.0f
#define COST_LEAF          15.0f   /* Deku Leaf swing; gliding is free */
#define COST_ROPE          10.0f   /* grappling hook */
#define COST_BOOMERANG     12.0f
#define BOOMERANG_WAIT     8.0f    /* seconds between throws in a fight; not in boss fights, some need it */
#define COST_HOOKSHOT      15.0f
#define COST_ARROW         12.0f
#define DRAIN_BOW          4.0f    /* a second, while the bow is up */
#define WHEEL_FOLLOWS_LINK 1       /* 0 = fixed spot near the hearts */

/* What may appear where an enemy dies, in percent. Never from bosses, Keese or Poes */
#define DARKNUT_CHANCE     5       /* one, of any of the three kinds */
#define POE_CHANCE         10      /* one */
#define FIRE_KEESE_CHANCE  15      /* one */
#define KEESE_CHANCE       20      /* one */
#define KEESE_LIMIT        6       /* no more appear with this many about */
/* The phantom ambush */
#define AMBUSH_ON          1
#define AMBUSH_EVERY       300.0f  /* seconds between ambushes */
#define AMBUSH_WARNING     15.0f   /* seconds the warning flashes before one */
#define AMBUSH_SECONDS     30.0f   /* how long they stay */
#define AMBUSH_DAMAGE      1.0f    /* hearts a hit costs, in any mode; set in the mod manager */
#define AMBUSH_HITS        5       /* hits to get rid of him */
#define AMBUSH_COUNT       1       /* phantoms: 1 or 2 */
#define AMBUSH_MUSIC       0x80000047 /* Phantom Ganon's theme from Ganon's Tower; 0x80000041 is the Fortress one */
#define AMBUSH_LAUGH       0x4941  /* his laugh, when the warning starts and when they come */
#define AMBUSH_SPEED       26.0f   /* units a frame when close, like an unarmed Moblin (Link runs at about 17) */
#define AMBUSH_SPEED_FAR   90.0f   /* and at most, while they are still far away */
#define AMBUSH_DISTANCE    1000.0f /* how far from Link he appears */
#define AMBUSH_TURNS       15      /* frames between spins at the normal idle time, like other enemies */
#define AMBUSH_REACH       230.0f  /* how far out his sword passes, until it has been measured */
#define AMBUSH_REST        150.0f  /* how close he comes between spins */
#define AMBUSH_CLIMB       45.0f   /* units a frame up or down after Link */
#define AMBUSH_SWORD       70.0f   /* how high on Link the sword hits */
#define BIG_LIMIT          2       /* same, for Poes and for Darknuts */

#define ACTOR_GROUP_ENEMY  2
#define MAX_TRACKED_ACTORS 128
#define MAX_EXEC_DEPTH     8

/* Bosses and their parts, by the game's actor numbers (fpcNm_*) */
static int actor_name(fopAc_ac_c* actor) {
    return *(s16*)((u8*)actor + 0x08);
}

static int is_boss(fopAc_ac_c* actor) {
    switch (actor_name(actor)) {
    case 0xD2: /* Zelda in the last fight */
    case 0xD3: /* Jalhalla */
    case 0xD9: /* Molgera */
    case 0xDA: /* Molgera's larvae */
    case 0xDF: /* Valoo in Gohma's room */
    case 0xE1: /* Big Octo */
    case 0xE2: /* Big Octo eye */
    case 0xEA: /* Gohma */
    case 0xEB: /* Kalle Demos */
    case 0xEC: /* Kalle Demos tentacle */
    case 0xED: /* Kalle Demos tentacle */
    case 0xEE: /* Helmaroc King */
    case 0xEF: /* Helmaroc King's mask etc. */
    case 0xF0: /* Gohdan */
    case 0xF1: /* Phantom Ganon */
    case 0xF3: /* Puppet Ganon */
    case 0xF4: /* Puppet Ganon, spider */
    case 0xF5: /* Puppet Ganon, snake */
    case 0xF6: /* Ganondorf */
    case 0xFA: /* the peg used in Gohma's fight */
        return 1;
    }
    return 0;
}

/* These use the health number to pick a phase or count parts, so changing it
   breaks the fight. Jalhalla makes one Poe per point, with room for only 15. */
static int keeps_health(fopAc_ac_c* actor) {
    switch (actor_name(actor)) {
    case 0xD2: case 0xD3: case 0xD9: case 0xDF: case 0xF0:
    case 0xF3: case 0xF4: case 0xF5: case 0xFA:
        return 1;
    }
    return 0;
}

/* Per-enemy execution stack (handles nesting + prevents animation speed leaks) */

static struct {
    fopAc_ac_c* actor;
    int boss;
    f32 rate; /* animation speed */
    f32 start_x;
    f32 start_z;
    int moved; /* extra movement added this step */
    const u16* frames;     /* frames its animations must not skip */
} s_exec_stack[MAX_EXEC_DEPTH];
static int s_exec_depth = 0;

static f32 s_idle = 0.0f; /* times IDLE_BASE; 0 = not read yet */

static s16 idle(int frames, int most) {
    if (s_idle <= 0.0f) {
        f32 want = (f32)wwhd_config_float("idle_time", IDLE_DEFAULT);
        s_idle = (want < 0.1f ? 0.1f : (want > 1.5f ? 1.5f : want)) / IDLE_BASE;
    }
    int wait = (int)((f32)frames * s_idle + 0.5f);
    return (s16)(wait < 1 ? 1 : (wait > most ? most : wait));
}

/* Animation speed */

static f32 s_saved_rate    = 1.0f;
static f32 s_scaled_rate   = 1.0f;
static int s_rate_modified = 0;

/* Bokoblin fields, from the decomp's d_a_bk.h */
#define BK_FIELD(p, type, off) (*(type*)((u8*)(p) + (off)))
#define BK_TIMER0(p)       BK_FIELD(p, s16, 0x418)
#define BK_HIO_ADDR        0x10462368 /* the shared Bokoblin settings */
#define BK_PLAYER_DIST(p)  BK_FIELD(p, f32, 0x434)
#define BK_TARGET_ANGLE(p) BK_FIELD(p, s16, 0x44A)
#define BK_MODE(p)         BK_FIELD(p, s16, 0x4A0)
#define BK_ACTION(p)       BK_FIELD(p, s16, 0x4A2)
#define BK_ATTACK_KIND(p)  BK_FIELD(p, s32, 0xCBC)
#define BK_ATTACK_STEP(p)  BK_FIELD(p, s32, 0xCC0)
#define BK_ATTACK_FRAME(p) BK_FIELD(p, f32, 0xCC4)

/* The game's own angle-from-direction function (cM_atan2s) */
WWHD_GAME_FUNC(0x020195B0, s16, game_atan2s, (f32 y, f32 x));

/* Link's movement per step, measured by the Link hook */
static f32 s_link_vx = 0.0f;
static f32 s_link_vz = 0.0f;
static f32 s_link_px = 0.0f;
static f32 s_link_pz = 0.0f;
static int s_was_kicking = 0;

/* Delayed swing */
static void* s_bait_bk = 0;
static int s_bait_left = 0;
static int s_bait_now = 0; /* holding the windup on this step */

static int s_armored = 0;

static void* s_bk = 0; /* the Bokoblin being updated, if any */
static f32 s_bk_frame = 0.0f;

static int bk_attacking(void* bk) {
    return BK_ACTION(bk) == 5 && BK_MODE(bk) == 1; /* BK_ACTION_FIGHT */
}

static int bk_kicking(void* bk) {
    return bk_attacking(bk) && BK_ATTACK_KIND(bk) == 2; /* bare-handed kick */
}

/* Frames of an animation that an enemy waits for ("is it frame 48 now?"). At 2x some
   would be stepped over and the move would never happen, so the animation always stops on
   these, for as long as one frame normally lasts. 0xFFFF ends each list */
static const u16 s_stalfos_frames[]  = {5, 6, 8, 10, 15, 24, 30, 32, 0xFFFF};
static const u16 s_darknut_frames[]  = {7, 14, 19, 20, 43, 0xFFFF};
static const u16 s_kargaroc_frames[] = {9, 18, 34, 0xFFFF};
static const u16 s_baba_frames[]     = {27, 0xFFFF};
static const u16 s_miniblin_frames[] = {6, 12, 0xFFFF};

/* How much of a frame each animation moves per step: at 60 fps some move half a frame every
   step, others a whole one every other step */
#define MAX_SHARES 256
static struct {
    void* anim;
    unsigned long long step;
    f32 share; /* 0 = not known yet */
} s_shares[MAX_SHARES];

static f32 anim_share(void* anim, int moving) {
    f32 dt = (f32)wwhd_logic_dt() * 30.0f;
    if (dt > 0.9f) {
        return 1.0f;
    }
    int i = ((u32)anim >> 4) % MAX_SHARES;
    unsigned long long step = wwhd_logic_step();
    if (s_shares[i].anim != anim) {
        if (!moving) {
            return 0.0f;
        }
        s_shares[i].anim = anim;
        s_shares[i].share = 0.0f;
    } else if (moving) {
        unsigned long long gap = step - s_shares[i].step;
        if (gap == 1) {
            s_shares[i].share = dt;
        } else if (gap == (unsigned long long)(int)(1.0f / dt + 0.5f)) {
            s_shares[i].share = 1.0f;
        }
    }
    if (moving) {
        s_shares[i].step = step;
    }
    return s_shares[i].share;
}

static f32 snap_rate(void* anim, f32 normal, f32 fast, int moving) {
    f32 share = anim_share(anim, moving);
    const u16* list = s_exec_stack[s_exec_depth - 1].frames;
    if (list == 0 || share <= 0.0f || normal <= 0.0f || fast <= normal) {
        return fast;
    }
    f32 now = BK_FIELD(anim, f32, 0x04);
    f32 next = now + fast * share;
    s16 end = BK_FIELD(anim, s16, 0x0A);
    if (BK_FIELD(anim, u8, 0x0E) == 2 && now < (f32)end && next > (f32)end) {
        next = (f32)end; /* a loop starts again from its first frame */
    }
    for (; *list != 0xFFFF; list++) {
        f32 stop = (f32)*list;
        if (now >= stop && now + normal * share < stop + 1.0f) {
            return normal; /* on it: stay as long as the game would */
        }
        if (now < stop && next > stop) {
            next = stop;
        }
    }
    return next < now + fast * share ? (next - now) / share : fast;
}

/* Animation speed for whichever enemy is updating now */
static f32 anim_rate(void) {
    if (s_exec_depth <= 0) {
        return 1.0f;
    }
    if (s_bk != 0) {
        if (bk_kicking(s_bk)) {
            return 1.0f; /* the kick keeps its normal speed */
        }
        if (s_bait_now) {
            return 0.0f;
        }
    }
    return s_exec_stack[s_exec_depth - 1].rate;
}

static void set_anim_rate(void* actor, f32 rate) {
    if (s_exec_depth > 0 && (void*)s_exec_stack[s_exec_depth - 1].actor == actor) {
        s_exec_stack[s_exec_depth - 1].rate = rate;
    }
}

static void set_frames(void* actor, const u16* frames) {
    if (s_exec_depth > 0 && (void*)s_exec_stack[s_exec_depth - 1].actor == actor) {
        s_exec_stack[s_exec_depth - 1].frames = frames;
    }
}

static void rate_scale(J3DFrameCtrl* self, int moving) {
    s_rate_modified = 0;
    if (s_exec_depth > 0 && self != 0) {
        s_saved_rate    = self->mRate;
        s_scaled_rate   = snap_rate(self, s_saved_rate, s_saved_rate * anim_rate(), moving);
        self->mRate     = s_scaled_rate;
        s_rate_modified = 1;
    }
}

static void rate_restore(J3DFrameCtrl* self) {
    if (s_rate_modified && self != 0) {
        /* Keep any change the game made (stop or reverse) */
        if (self->mRate == s_scaled_rate) {
            self->mRate = s_saved_rate;
        } else if (self->mRate == -s_scaled_rate) {
            self->mRate = -s_saved_rate;
        }
        s_rate_modified = 0;
    }
}

/* frame_update (027F2FC4) advances an animation each step */
WWHD_HOOK(WWHD_ADDR_frame_update, anim_pre, (J3DFrameCtrl* self)) {
    rate_scale(self, 1);
}
WWHD_HOOK_RETURN(WWHD_ADDR_frame_update, anim_post, (J3DFrameCtrl* self)) {
    rate_restore(self);
}

/* checkPass asks "is the animation passing frame N on this step?". It has to know
   the real speed, or at 2x it misses every other frame and attacks get stuck. */
WWHD_HOOK(WWHD_ADDR_frame_checkPass_027F2BF8, pass_pre, (J3DFrameCtrl* self)) {
    rate_scale(self, 0);
}
WWHD_HOOK_RETURN(WWHD_ADDR_frame_checkPass_027F2BF8, pass_post, (J3DFrameCtrl* self)) {
    rate_restore(self);
}

/* Enemy health */

static struct {
    fopAc_ac_c* actor;
    s8 boosted_max;
} s_tracked[MAX_TRACKED_ACTORS];
static int s_next_slot = 0;

static void boost_health(fopAc_ac_c* actor) {
    /* 1 HP stays 1: some of those are switches, and Keese should fall in one hit */
    if (actor->max_health <= 1 || actor->health != actor->max_health || keeps_health(actor)) {
        return;
    }

    int slot = -1;
    int empty_slot = -1;
    for (int i = 0; i < MAX_TRACKED_ACTORS; i++) {
        if (s_tracked[i].actor == actor) {
            slot = i;
            break;
        }
        if (empty_slot < 0 && s_tracked[i].actor == 0) {
            empty_slot = i;
        }
    }

    if (slot >= 0 && s_tracked[slot].boosted_max == actor->max_health) {
        return; /* already boosted */
    }
    if (slot < 0) {
        if (empty_slot >= 0) {
            slot = empty_slot;
        } else {
            slot = s_next_slot;
            s_next_slot = (s_next_slot + 1) % MAX_TRACKED_ACTORS;
        }
    }

    int boosted = (int)actor->max_health * 5 / 2; /* 2.5x, rounded down */
    if (boosted > 127) {
        boosted = 127; /* health is a signed byte */
    }
    actor->max_health = (s8)boosted;
    actor->health     = (s8)boosted;

    s_tracked[slot].actor       = actor;
    s_tracked[slot].boosted_max = (s8)boosted;
}

static void foe_forget(void* p);
static void nudge_forget(void* p);

static fopAc_ac_c* s_link = 0; /* set by the Link hook below */
static u32 s_copies[2];        /* the ambushing phantoms, by process number; 0 = gone */

static int is_copy(void* p) {
    u32 id = *(u32*)((u8*)p + 0x04);
    return actor_name((fopAc_ac_c*)p) == 0xF1 && id != 0 && (id == s_copies[0] || id == s_copies[1]);
}
static int s_new_link = 1;     /* a new Link was loaded: a save, a new area... */
static void* s_dead[16];       /* enemies already counted as defeated */
static int s_dead_next = 0;

WWHD_HOOK(WWHD_ADDR_fopAc_Delete, fopAc_Delete_pre, (fopAc_ac_c* actor)) {
    if (actor == 0) {
        return;
    }
    foe_forget(actor);
    nudge_forget(actor);
    if (is_copy(actor)) {
        u32 id = *(u32*)((u8*)actor + 0x04);
        for (int i = 0; i < 2; i++) {
            if (s_copies[i] == id) {
                s_copies[i] = 0;
            }
        }
    }
    if (actor == s_link) {
        s_link = 0;
        s_new_link = 1;
    }
    for (int i = 0; i < 16; i++) {
        if (s_dead[i] == (void*)actor) {
            s_dead[i] = 0;
        }
    }
    for (int i = 0; i < MAX_TRACKED_ACTORS; i++) {
        if (s_tracked[i].actor == actor) {
            s_tracked[i].actor       = 0;
            s_tracked[i].boosted_max = 0;
            break;
        }
    }
}

/* Per-enemy step: health + animation + movement */

static int near_link(fopAc_ac_c* actor) {
    if (s_link == 0) {
        return 0;
    }
    f32 x = actor->current.pos.x - s_link->current.pos.x;
    f32 z = actor->current.pos.z - s_link->current.pos.z;
    return x * x + z * z <= NEAR_LINK_RANGE * NEAR_LINK_RANGE;
}

/* Seconds of "in combat" left; topped up while a living enemy is near Link */
static f32 s_combat = 0.0f;

static void note_threat(fopAc_ac_c* actor) {
    if (s_link == 0 || actor->health <= 0 || actor->max_health <= 0) {
        return;
    }
    f32 x = actor->current.pos.x - s_link->current.pos.x;
    f32 y = actor->current.pos.y - s_link->current.pos.y;
    f32 z = actor->current.pos.z - s_link->current.pos.z;
    if (x * x + z * z < 1200.0f * 1200.0f && y < 700.0f && y > -700.0f) {
        s_combat = 3.0f;
    }
}

/* Keese about, and whether a boss is */
static unsigned long long s_crowd_step = 0;
static int s_keese_now = 0;
static int s_keese = 0;
static int s_poes_now = 0;
static int s_poes = 0;
static int s_knights_now = 0;
static int s_knights = 0;
static f32 s_boss_near = 0.0f; /* seconds since a boss was last seen, counting down */

static void note_crowd(fopAc_ac_c* actor) {
    if (wwhd_logic_step() != s_crowd_step) {
        s_crowd_step = wwhd_logic_step();
        s_keese = s_keese_now;
        s_keese_now = 0;
        s_poes = s_poes_now;
        s_poes_now = 0;
        s_knights = s_knights_now;
        s_knights_now = 0;
    }
    int name = actor_name(actor);
    s_keese_now += name == 0xD7;
    s_poes_now += name == 0xD4;
    s_knights_now += name == 0xBF;
    if (is_boss(actor) && !is_copy(actor)) {
        s_boss_near = 2.0f;
    }
}

WWHD_HOOK(WWHD_ADDR_fopAc_Execute, fopAc_Execute_pre, (fopAc_ac_c* actor)) {
    if (actor != 0 && actor->group == ACTOR_GROUP_ENEMY) {
        boost_health(actor);
        note_crowd(actor);
        note_threat(actor);
        if (s_exec_depth < MAX_EXEC_DEPTH) {
            s_exec_stack[s_exec_depth].actor   = actor;
            s_exec_stack[s_exec_depth].boss    = is_boss(actor);
            s_exec_stack[s_exec_depth].rate    =
                s_exec_stack[s_exec_depth].boss ? BOSS_ANIM_MULTIPLIER : ANIM_MULTIPLIER;
            s_exec_stack[s_exec_depth].frames  = 0;
            s_exec_stack[s_exec_depth].start_x = actor->current.pos.x;
            s_exec_stack[s_exec_depth].start_z = actor->current.pos.z;
            s_exec_stack[s_exec_depth].moved   = 0;
            s_exec_depth++;
        }
    }
}

WWHD_HOOK_RETURN(WWHD_ADDR_fopAc_Execute, fopAc_Execute_post, (fopAc_ac_c* actor)) {
    if (actor == 0 || s_exec_depth <= 0) {
        return;
    }
    /* Match against the stack top, not actor->group, so mid-frame group changes can't leak */
    if (s_exec_stack[s_exec_depth - 1].actor == actor) {
        s_exec_depth--;
    }
}

/* Steps an enemy should take next time it moves (lunges, homing kicks) */
#define MAX_NUDGES 32
static struct {
    fopAc_ac_c* actor;
    f32 x;
    f32 z;
} s_nudges[MAX_NUDGES];
static int s_nudge_next = 0;

static void nudge(fopAc_ac_c* actor, f32 x, f32 z) {
    int slot = -1;
    for (int i = 0; i < MAX_NUDGES; i++) {
        if (s_nudges[i].actor == actor) {
            slot = i;
        }
    }
    if (slot < 0) {
        slot = s_nudge_next;
        s_nudge_next = (s_nudge_next + 1) % MAX_NUDGES;
        s_nudges[slot].actor = actor;
        s_nudges[slot].x = 0.0f;
        s_nudges[slot].z = 0.0f;
    }
    s_nudges[slot].x += x;
    s_nudges[slot].z += z;
}

static void nudge_forget(void* p) {
    for (int i = 0; i < MAX_NUDGES; i++) {
        if ((void*)s_nudges[i].actor == p) {
            s_nudges[i].actor = 0;
        }
    }
}

/* All extra movement goes in here: after the enemy has moved itself and just before the game
   checks that move against walls and ground. So the check covers all of it, and he is drawn
   where he ends up */
WWHD_HOOK(WWHD_ADDR_dBgS_Acch_CrrPos, wall_check_pre, (u8* acch)) {
    if (acch == 0 || s_exec_depth <= 0) {
        return;
    }
    fopAc_ac_c* actor = s_exec_stack[s_exec_depth - 1].actor;
    if (s_exec_stack[s_exec_depth - 1].moved || *(void**)(acch + 0x2C) != (void*)&actor->current.pos) {
        return; /* once a step, and only the check for his own position */
    }
    s_exec_stack[s_exec_depth - 1].moved = 1;
    f32 x = 0.0f;
    f32 z = 0.0f;
    f32 dx = actor->current.pos.x - s_exec_stack[s_exec_depth - 1].start_x;
    f32 dz = actor->current.pos.z - s_exec_stack[s_exec_depth - 1].start_z;
    if (!s_exec_stack[s_exec_depth - 1].boss && !near_link(actor) &&
        dx * dx + dz * dz <= MAX_STEP_MOVE * MAX_STEP_MOVE) {
        x = dx * (MOVE_MULTIPLIER - 1.0f);
        z = dz * (MOVE_MULTIPLIER - 1.0f);
    }
    for (int i = 0; i < MAX_NUDGES; i++) {
        if (s_nudges[i].actor == actor) {
            x += s_nudges[i].x;
            z += s_nudges[i].z;
            s_nudges[i].actor = 0;
        }
    }
    actor->current.pos.x += x;
    actor->current.pos.z += z;
}

/* ---- Attacks that follow Link ---- */

/* Is Link dodging? (mCurProc, his current move) */
static int link_dodging(void) {
    if (s_link == 0) {
        return 0;
    }
    switch (BK_FIELD(s_link, s32, 0x65F0)) {
    case 0x1E: /* roll */
    case 0x1F: /* roll into a wall */
    case 0x21: /* side roll */
    case 0x60: /* parry roll */
        return 1;
    case 0x0A: /* side hop */
    case 0x22: /* backflip */
        return HOPS_ARE_DODGES;
    }
    return 0;
}

/* What each attacking enemy is up to */
#define MAX_FOES 32
typedef struct {
    void* actor;
    int active;      /* attacking now */
    int dodged;      /* Link got away from this attack */
    int unblockable; /* this attack goes through the shield */
    f32 warn;        /* seconds it is still held back */
    f32 show;        /* seconds left of the "!" */
    int feint;       /* this attack will be held back, without a "!" */
    f32 windup;      /* seconds into a boss's windup */
} foe_t;
static foe_t s_foes[MAX_FOES];
static int s_foe_next = 0;
static f32 s_dodge_age = 9.0f; /* seconds since Link last dodged */

static foe_t* foe_find(void* p) {
    for (int i = 0; i < MAX_FOES; i++) {
        if (s_foes[i].actor == p) {
            return &s_foes[i];
        }
    }
    return 0;
}

/* The game skips an actor's update while bit 1 here is set, but still draws it */
static void foe_hold(foe_t* f, int hold) {
    u8* pause = (u8*)f->actor + 0x0B;
    *pause = hold ? (u8)(*pause | 1) : (u8)(*pause & ~1);
}

static foe_t* foe_get(void* p) {
    foe_t* f = foe_find(p);
    for (int i = 0; f == 0 && i < MAX_FOES; i++) {
        s_foe_next = (s_foe_next + 1) % MAX_FOES;
        if (s_foes[s_foe_next].actor == 0 || s_foes[s_foe_next].warn <= 0.0f) {
            f = &s_foes[s_foe_next];
        }
    }
    if (f != 0 && f->actor != p) {
        f->actor = p;
        f->active = 0;
        f->dodged = 0;
        f->unblockable = 0;
        f->warn = 0.0f;
        f->show = 0.0f;
        f->feint = 0;
        f->windup = 0.0f;
    }
    return f;
}

static void foe_forget(void* p) {
    foe_t* f = foe_find(p);
    if (f != 0) {
        f->actor = 0;
        f->warn = 0.0f;
        f->show = 0.0f;
    }
}

static u32 s_random = 0x2F6E2B1;
static int roll_100(void) {
    s_random = s_random * 1664525u + 1013904223u + (u32)wwhd_logic_step();
    return (int)((s_random >> 16) % 100);
}
static int percent(int chance) {
    return roll_100() < chance;
}

WWHD_GAME_FUNC(0x025E1988, void, game_sound_start, (u32 sound));
WWHD_GAME_FUNC(0x025E1AE0, void, game_sound_stop, (u32 sound, s32 fade));
WWHD_GAME_FUNC(0x025E1B24, u32, game_sound_playing, (u32 sound));
static int s_alarm = 0;

/* Call every step with whether the enemy is attacking. When an attack starts it may
   become an unblockable one: the enemy holds its windup while a "!" shows. */
static void attack_begin(void* p, int attacking) {
    foe_t* f = attacking ? foe_get(p) : foe_find(p);
    if (f == 0) {
        return;
    }
    if (!attacking) {
        f->active = 0;
        f->unblockable = 0;
        f->feint = 0;
        return;
    }
    if (f->active) {
        return;
    }
    f->active = 1;
    f->unblockable = 0;
    f->feint = 0;
    if (s_link != 0 && percent(UNBLOCKABLE_CHANCE)) {
        fopAc_ac_c* actor = (fopAc_ac_c*)p;
        f32 dx = s_link->current.pos.x - actor->current.pos.x;
        f32 dz = s_link->current.pos.z - actor->current.pos.z;
        if (dx * dx + dz * dz < 1000.0f * 1000.0f) {
            f->unblockable = 1;
            f->warn = WARNING_SECONDS;
            f->show = WARNING_SHOWS;
            foe_hold(f, 1);
            if (WARNING_SOUND != 0 && !game_sound_playing(WARNING_SOUND)) {
                game_sound_start(WARNING_SOUND);
                s_alarm = 1;
            }
        }
    }
    if (s_link != 0 && !f->unblockable && percent(FEINT_CHANCE)) {
        f->feint = 1;
    }
}

/* Hold a chosen attack back now. He stands still for a moment, then goes on */
static void feint_now(void* p) {
    foe_t* f = foe_find(p);
    if (f != 0 && f->feint) {
        f->feint = 0;
        f->warn = FEINT_SECONDS;
        foe_hold(f, 1);
    }
}

/* An event has started: let everyone go */
static void foes_release(void) {
    for (int i = 0; i < MAX_FOES; i++) {
        if (s_foes[i].actor != 0 && s_foes[i].warn > 0.0f) {
            foe_hold(&s_foes[i], 0);
        }
        s_foes[i].warn = 0.0f;
        s_foes[i].show = 0.0f;
        s_foes[i].feint = 0;
    }
}

/* Once a step: let warned enemies go when their time is up */
static unsigned long long s_foes_ran = 0;

static void foes_step(f32 dt) {
    int warning = 0;
    s_foes_ran = wwhd_logic_step();
    for (int i = 0; i < MAX_FOES; i++) {
        if (s_foes[i].actor != 0 && s_foes[i].warn > 0.0f) {
            s_foes[i].warn -= dt;
            if (s_foes[i].warn <= 0.0f) {
                foe_hold(&s_foes[i], 0);
            }
        }
        if (s_foes[i].actor != 0 && s_foes[i].show > 0.0f) {
            s_foes[i].show -= dt;
            if (((fopAc_ac_c*)s_foes[i].actor)->health <= 0) {
                s_foes[i].show = 0.0f; /* killed */
            }
            if (s_foes[i].show > 0.0f) {
                warning = 1;
            }
        }
    }
    if (s_alarm && !warning) {
        s_alarm = 0;
        game_sound_stop(WARNING_SOUND, 3);
    }
}

static void turn_limited(fopAc_ac_c* actor, s16 aim, int rate) {
    int diff = (s16)(aim - actor->current.angle.y);
    if (diff > rate) {
        diff = rate;
    } else if (diff < -rate) {
        diff = -rate;
    }
    actor->current.angle.y = (s16)(actor->current.angle.y + diff);
    actor->shape_angle.y = actor->current.angle.y;
}

/* Has Link dodged this attack? A dodge counts from `open` on. One made earlier
   doesn't, so rolling too soon still gets him hit. */
static int attack_dodged(void* p, f32 frame, f32 open) {
    foe_t* f = foe_get(p);
    if (f == 0) {
        return 0;
    }
    if (frame < open) {
        f->dodged = 0;
    } else if (link_dodging() || (f->unblockable && s_dodge_age < 0.25f)) {
        f->dodged = 1; /* a dodge made just as the "!" ends counts too */
    }
    return f->dodged;
}

static f32 approx_sin(int angle) { /* game angle: 0x10000 = full turn */
    f32 x = (f32)(s16)angle * (1.0f / 32768.0f); /* -1..1 is -180..180 degrees */
    f32 y = 4.0f * x * (1.0f - (x < 0.0f ? -x : x));
    return 0.225f * (y * (y < 0.0f ? -y : y) - y) + y;
}

static f32 clampf(f32 v, f32 lo, f32 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static f32 root(f32 v) { /* square root */
    if (v <= 0.0f) {
        return 0.0f;
    }
    f32 r = v > 1.0f ? v * 0.5f : 1.0f;
    for (int i = 0; i < 16; i++) {
        r = 0.5f * (r + v / r);
    }
    return r;
}

/* This step's length in the game's own 30ths of a second */
static f32 step_frames(void) {
    return clampf((f32)wwhd_logic_dt() * 30.0f, 0.2f, 1.0f);
}

/* Keep a swing pointed at Link until its last hitting frame, and step in to
   `reach` if he backs away, unless he dodges */
static void track_swing(void* p, f32 frame, f32 hit_start, f32 hit_end, f32 reach) {
    fopAc_ac_c* actor = (fopAc_ac_c*)p;
    if (frame >= hit_start * 0.5f && frame < hit_start - 1.0f) {
        feint_now(p); /* weapon raised */
    }
    f32 open = hit_start - DODGE_FRAMES;
    if (open < 4.0f) {
        open = 4.0f; /* always leave a start, where the last attack's dodge is forgotten */
    }
    if (s_link == 0 || attack_dodged(p, frame, open) || frame > hit_end) {
        return;
    }
    f32 dx = s_link->current.pos.x - actor->current.pos.x;
    f32 dz = s_link->current.pos.z - actor->current.pos.z;
    if (dx * dx + dz * dz <= TRACK_RANGE * TRACK_RANGE) {
        turn_limited(actor, game_atan2s(dx, dz), TRACK_TURN_RATE);
        f32 dy = s_link->current.pos.y - actor->current.pos.y;
        f32 gap = root(dx * dx + dz * dz) - reach;
        if (gap > 0.0f && dy < 100.0f && dy > -100.0f) {
            f32 dt = step_frames();
            f32 step = gap < SWING_STEP * dt ? gap : SWING_STEP * dt;
            nudge(actor, approx_sin(actor->current.angle.y) * step,
                  approx_sin(actor->current.angle.y + 0x4000) * step);
        }
    }
}

/* Leaps and dives. Call every step. Returns 1 while the attack is on and Link
   hasn't dodged it, so the caller should keep aiming. */
static int aiming(void* p, int attacking) {
    if (s_link == 0) {
        return 0;
    }
    if (!attacking) {
        foe_t* f = foe_find(p);
        if (f != 0) {
            f->dodged = 0; /* ready for the next attack */
        }
        return 0;
    }
    return !attack_dodged(p, 1.0f, 0.0f);
}

static int homing(void* p, int attacking) {
    attack_begin(p, attacking);
    feint_now(p); /* before he leaves the ground */
    return aiming(p, attacking);
}

/* Aim a leaping enemy at Link and give it the speed to reach him */
static void home_leap(void* p, int turn, f32 min_speed, f32 max_speed) {
    fopAc_ac_c* actor = (fopAc_ac_c*)p;
    f32 dx = s_link->current.pos.x - actor->current.pos.x;
    f32 dz = s_link->current.pos.z - actor->current.pos.z;
    f32 d = dx * dx + dz * dz;
    if (d < 40.0f * 40.0f) {
        return; /* on top of him */
    }
    turn_limited(actor, game_atan2s(dx, dz), turn);
    if (actor->speedF > 0.0f) { /* 0 = blocked, negative = bounced off the shield */
        actor->speedF = clampf(root(d) * (1.0f / 8.0f), min_speed, max_speed);
    }
}

/* ---- Homing jump kick ---- */

/* Steers the kicking foot (joint 14, which carries the hit) into Link while the
   Bokoblin is in the air. The game moves enemies by speed / 4 a frame, with a
   launch speed of 105 up and gravity 12. `dt` is the step length in frames. */
static void kick_home(void* bk, f32 dt) {
    fopAc_ac_c* actor = (fopAc_ac_c*)bk;
    f32* radius = &BK_FIELD(bk, f32, 0x12C4); /* mWeaponSph's radius */
    if (!s_was_kicking) {
        attack_dodged(bk, 0.0f, 1.0f); /* new kick: forget the last dodge */
    }
    if (s_link == 0 || BK_FIELD(bk, s16, 0xCD8) != 0) { /* mAtHitWait: already hit */
        return;
    }
    if (attack_dodged(bk, 1.0f, 0.0f)) {
        *radius = 1.0f; /* dodged: he sails past and can't clip Link */
        return;
    }
    *radius = KICK_HIT_RADIUS;

    f32 bx = s_link->current.pos.x - actor->current.pos.x;
    f32 bz = s_link->current.pos.z - actor->current.pos.z;
    if (bx * bx + bz * bz > 40.0f * 40.0f) {
        turn_limited(actor, game_atan2s(bx, bz), KICK_TURN_RATE);
        BK_FIELD(bk, s16, 0x9A0) = actor->current.angle.y; /* mTurnTargetY */
    }

    /* Close the gap in the first part of the jump, then stay on him */
    f32 time = clampf((105.0f + actor->speed.y) * (0.5f / 12.0f), 2.0f, 9.0f);
    f32 vx = (s_link->current.pos.x - BK_FIELD(bk, f32, 0x650)) / time + s_link_vx / dt;
    f32 vz = (s_link->current.pos.z - BK_FIELD(bk, f32, 0x658)) / time + s_link_vz / dt;
    f32 sn = approx_sin(actor->current.angle.y);
    f32 cs = approx_sin(actor->current.angle.y + 0x4000);
    f32 ahead = clampf(vx * sn + vz * cs, 0.0f, KICK_MAX_SPEED);
    f32 side  = clampf(vx * cs - vz * sn, -KICK_MAX_SPEED, KICK_MAX_SPEED);
    actor->speedF = ahead * 4.0f;
    nudge(actor, cs * side * dt, -sn * side * dt);
}

/* ---- Bokoblin attacks ---- */

WWHD_HOOK(WWHD_ADDR_daBk_Execute, bk_execute_pre, (void* bk)) {
    s_bk = bk;
    s_was_kicking = bk != 0 && bk_kicking(bk);
    s_armored = 0;
    s_bait_now = 0;
    if (bk != 0 && bk == s_bait_bk && s_bait_left > 0) {
        /* Hold the sword raised, after he has stopped turning (frame 10) */
        if (bk_attacking(bk) && BK_ATTACK_KIND(bk) == 0 && BK_ATTACK_STEP(bk) == 0 &&
            BK_ATTACK_FRAME(bk) >= 12.0f) {
            s_bait_now = 1;
            s_bait_left--;
        }
    }
    u8* hio = (u8*)&WWHD_GAME_DATA(BK_HIO_ADDR, u8); /* right address on every region */
    /* Normal sight until this Bokoblin is fighting, so stealth still works.
       The settings are shared, so set them for each one before it updates. */
    int alert = bk != 0 && (BK_ACTION(bk) == 4 || BK_ACTION(bk) == 5);
    BK_FIELD(hio, s16, 0x30) = alert ? BK_VIEW_ANGLE : 0x6590;
    BK_FIELD(hio, f32, 0x24) = alert ? BK_NOTICE_DIST : 1000.0f;
    BK_FIELD(hio, f32, 0x40) = alert ? BK_SIGHT_FRONT : 500.0f;
    BK_FIELD(hio, s16, 0x74)  = idle(BK_ATTACK_WAIT, 35);
    BK_FIELD(hio, f32, 0x78)  = BK_ATTACK_CHANCE;
    BK_FIELD(hio, s16, 0x100) = idle(BK_WAIT_MIN, 200);
    BK_FIELD(hio, s16, 0x102) = idle(BK_WAIT_MAX, 500);
    if (bk != 0) {
        s_bk_frame = BK_ATTACK_FRAME(bk);
    }
}

WWHD_HOOK_RETURN(WWHD_ADDR_daBk_Execute, bk_execute_post, (void* bk)) {
    s_bk = 0;
    if (bk != 0 && BK_ACTION(bk) == 14) {
        /* Skip the pause to look at Link after landing a hit */
        BK_ACTION(bk) = 4;
        BK_MODE(bk) = 0;
        BK_FIELD(bk, s16, 0x41A) = 0; /* mTimers[1] */
    }
    if (bk != 0 && BK_ACTION(bk) == 4 && BK_MODE(bk) >= 3 &&
        BK_FIELD(bk, s16, 0x41A) > idle(BK_COMBAT_WAIT, 40)) {
        BK_FIELD(bk, s16, 0x41A) = idle(BK_COMBAT_WAIT, 40); /* circle, then go again */
    }
    /* Dizzy (BK_ACTION_D_MAHI). Stars start at timer 80, so cut after that */
    if (bk != 0 && BK_ACTION(bk) == 18 &&
        BK_TIMER0(bk) <= 79 && BK_TIMER0(bk) > BK_DIZZY_CAP) {
        BK_TIMER0(bk) = BK_DIZZY_CAP;
    }
    if (bk != 0) {
        attack_begin(bk, bk_attacking(bk));
        foe_t* f = foe_find(bk);
        if (f != 0) {
            f->feint = 0; /* his swings have their own delay, below */
        }
    }
    if (bk == 0 || !bk_attacking(bk)) {
        return;
    }
    if (s_bait_now) {
        BK_ATTACK_FRAME(bk) = s_bk_frame; /* keep hit timing paused too */
        track_swing(bk, BK_ATTACK_FRAME(bk), BK_FIELD(bk, f32, 0xCC8), BK_FIELD(bk, f32, 0xCCC), 100000.0f);
        return;
    }
    if (BK_ATTACK_KIND(bk) == 0 && BK_ATTACK_STEP(bk) == 0 &&
        BK_ATTACK_FRAME(bk) < s_bk_frame + 0.5f && BK_ATTACK_FRAME(bk) < 3.0f) {
        /* A new swing: delay about 1 in 3 */
        s_bait_bk = bk;
        s_bait_left = (wwhd_logic_step() % 3 == 0) ? BK_BAIT_STEPS : 0;
    }
    if (BK_ATTACK_KIND(bk) != 2) {
        /* Weapon swings: keep the hit window in step with the 2x animation */
        f32 moved = BK_ATTACK_FRAME(bk) - s_bk_frame;
        if (moved > 0.0f) {
            BK_ATTACK_FRAME(bk) += moved * (ANIM_MULTIPLIER - 1.0f);
        }
        track_swing(bk, BK_ATTACK_FRAME(bk), BK_FIELD(bk, f32, 0xCC8), BK_FIELD(bk, f32, 0xCCC), 130.0f);
    } else if (BK_ATTACK_STEP(bk) == 0) {
        kick_home(bk, step_frames());
    }
}

/* Hyper armor: a light sword hit does damage but doesn't swap in the hit
   animation, so the run or attack carries on. Jump attacks still knock down. */
WWHD_HOOK_RETURN(WWHD_ADDR_attackCheck_025192A8, bk_armor_post, (fopAc_ac_c* actor, u8* hit)) { /* cc_at_check */
    if (s_bk == 0 || actor != (fopAc_ac_c*)s_bk || hit == 0 || s_link == 0) {
        return;
    }
    s16 action = BK_ACTION(s_bk);
    u8 dead = hit[0x09];
    u8 type = hit[0x0A];                        /* 1 = sword */
    u8 cut = BK_FIELD(s_link, u8, 0x3AC);       /* 5 = jump attack */
    if ((action == 4 || action == 5) && type == 1 && !dead && cut != 5) {
        hit[0x0A] = 0;
        s_armored = 1;
    }
}

WWHD_HOOK(WWHD_ADDR_damage_reaction, bk_poise_pre, (u32 dr)) {
    u8* bk = (u8*)s_bk;
    if (bk == 0 || !s_armored || dr != (u32)(bk + 0x49C)) {
        return;
    }
    s_armored = 0;
    BK_FIELD(bk, s32, 0x8F4) = 0;    /* hit flags: no flinch */
    BK_FIELD(bk, s16, 0x95A) = 0;    /* hit stun */
    BK_FIELD(bk, f32, 0x9A4) = 0.0f; /* pushback */
}

/* ---- Other enemies: shorter pauses, only while they are fighting ---- */

static void cap_timer(void* p, int off, int cap) {
    cap = idle(cap, 1000); /* never longer than the game made it */
    if (BK_FIELD(p, s16, off) > cap) {
        BK_FIELD(p, s16, off) = (s16)cap;
    }
}

/* Moblins and Darknuts share the Bokoblin's action numbers:
   4 = closing in or circling, 14 = looking at Link after a hit */
static void shorten_pauses(void* p, int mode, int action, int wait, int roll) {
    s16 act = BK_FIELD(p, s16, action);
    if (act == 4 && BK_FIELD(p, s16, mode) >= 3) {
        cap_timer(p, wait, FOE_COMBAT_WAIT);
        cap_timer(p, roll, FOE_ATTACK_WAIT);
    } else if (act == 14) {
        cap_timer(p, wait, FOE_LOOK_WAIT);
    }
}

static f32 s_mo_frame = 0.0f;

WWHD_HOOK(WWHD_ADDR_daMo2_Execute, moblin_pre, (void* p)) {
    if (p != 0) {
        s_mo_frame = BK_FIELD(p, f32, 0x2470);
    }
}

WWHD_HOOK_RETURN(WWHD_ADDR_daMo2_Execute, moblin_post, (void* p)) {
    if (p == 0) {
        return;
    }
    shorten_pauses(p, 0x8C0, 0x8C2, 0x84A, 0x850);
    /* action 5, mode 1 = attacking; 0x2486 is negative after a blocked swing */
    attack_begin(p, BK_FIELD(p, s16, 0x8C2) == 5 && BK_FIELD(p, s16, 0x8C0) == 1);
    if (BK_FIELD(p, s16, 0x8C2) == 5 && BK_FIELD(p, s16, 0x8C0) == 1 && BK_FIELD(p, s8, 0x2486) > 0) {
        /* Keep the hit window in step with the 2x animation */
        f32 moved = BK_FIELD(p, f32, 0x2470) - s_mo_frame;
        if (moved > 0.0f) {
            BK_FIELD(p, f32, 0x2470) += moved * (ANIM_MULTIPLIER - 1.0f);
        }
        track_swing(p, BK_FIELD(p, f32, 0x2470), BK_FIELD(p, f32, 0x2474), BK_FIELD(p, f32, 0x2478), 200.0f);
        /* The game keeps turning him to this angle, so keep the two in agreement */
        BK_FIELD(p, s16, 0x8BC + 0x504) = ((fopAc_ac_c*)p)->current.angle.y;
    }
}

WWHD_HOOK(WWHD_ADDR_daTn_Execute, darknut_pre, (void* p)) {
    set_frames(p, s_darknut_frames);
}

WWHD_HOOK_RETURN(WWHD_ADDR_daTn_Execute, darknut_post, (void* p)) {
    if (p == 0) {
        return;
    }
    shorten_pauses(p, 0x594, 0x596, 0x4FA, 0x4FE);
    attack_begin(p, BK_FIELD(p, s16, 0x596) == 5 && BK_FIELD(p, s16, 0x594) == 1);
    if (BK_FIELD(p, s16, 0x596) == 5 && BK_FIELD(p, s16, 0x594) == 1 && BK_FIELD(p, s8, 0xDB6) > 0) {
        /* First and last hitting frames of each attack, from the game's code */
        static const u8 first[5] = {19, 14, 7, 20, 20};
        static const u8 last[5]  = {26, 28, 9, 24, 26};
        s32 type = BK_FIELD(p, s32, 0xD98);
        u8* morf = BK_FIELD(p, u8*, 0x3E0);
        if (type >= 0 && type < 5 && morf != 0) {
            track_swing(p, BK_FIELD(morf, f32, 0x9C), (f32)first[type], (f32)last[type], 170.0f);
        }
    }
}

/* The game turns a Miniblin toward Link through the whole stab, so what's missing is
   reaching him, and missing him once he has dodged */
static s16 s_pt_angle = 0;
WWHD_HOOK(WWHD_ADDR_daPt_Execute, miniblin_pre, (void* p)) {
    if (p != 0) {
        s_pt_angle = ((fopAc_ac_c*)p)->current.angle.y;
        set_frames(p, s_miniblin_frames);
    }
}

WWHD_HOOK_RETURN(WWHD_ADDR_daPt_Execute, miniblin_post, (void* p)) {
    /* action 2 = attacking, mode 3 = winding up the stab */
    if (p == 0) {
        return;
    }
    int stab = BK_FIELD(p, s16, 0x3EE) == 2 && BK_FIELD(p, s16, 0x3F0) == 3;
    int aimed = homing(p, stab);
    if (!stab || s_link == 0) {
        return;
    }
    cap_timer(p, 0x424, PT_WINDUP);
    fopAc_ac_c* actor = (fopAc_ac_c*)p;
    if (!aimed) {
        actor->current.angle.y = s_pt_angle; /* dodged: he stabs where Link was */
        return;
    }
    f32 dx = s_link->current.pos.x - actor->current.pos.x;
    f32 dy = s_link->current.pos.y - actor->current.pos.y;
    f32 dz = s_link->current.pos.z - actor->current.pos.z;
    f32 far = root(dx * dx + dz * dz);
    f32 gap = far - PT_REACH;
    if (gap > 0.0f && far < TRACK_RANGE && dy < 100.0f && dy > -100.0f) {
        f32 step = SWING_STEP * step_frames();
        step = step < gap ? step : gap;
        nudge(actor, dx / far * step, dz / far * step);
    }
}

/* ---- Every other enemy ---- */

#define U8(p, off)   BK_FIELD(p, u8, off)
#define S16(p, off)  BK_FIELD(p, s16, off)
#define F32(p, off)  BK_FIELD(p, f32, off)

static s16 angle_to_link(void* p) {
    fopAc_ac_c* actor = (fopAc_ac_c*)p;
    return game_atan2s(s_link->current.pos.x - actor->current.pos.x,
                       s_link->current.pos.z - actor->current.pos.z);
}

static int link_within(void* p, f32 range) {
    fopAc_ac_c* actor = (fopAc_ac_c*)p;
    if (s_link == 0) {
        return 0;
    }
    f32 dx = s_link->current.pos.x - actor->current.pos.x;
    f32 dz = s_link->current.pos.z - actor->current.pos.z;
    return dx * dx + dz * dz < range * range;
}

/* Move a dive's saved target onto Link */
static void aim_at_link(void* p, int off, f32 height) {
    F32(p, off)     = s_link->current.pos.x;
    F32(p, off + 4) = s_link->current.pos.y + height;
    F32(p, off + 8) = s_link->current.pos.z;
}

/* Keese and Fire Keese: 2 circling, 3 diving, 4 bounced off */
WWHD_HOOK_RETURN(WWHD_ADDR_daKi_Execute, keese_post, (void* p)) {
    if (p == 0) return;
    int state = (s8)U8(p, 0x48B);
    if (homing(p, state == 3) && S16(p, 0x4C2) > 6) aim_at_link(p, 0x49C, 80.0f);
    if (state == 2) cap_timer(p, 0x4C4, 12); /* 30: between attack rolls */
    if (state == 4) cap_timer(p, 0x4C2, 12); /* 30: after a hit */
}

/* Kargaroc: behaviour 3 fighting; 4 hovering, 6 diving */
WWHD_HOOK(WWHD_ADDR_daBb_Execute, kargaroc_pre, (void* p)) {
    set_frames(p, s_kargaroc_frames);
}
WWHD_HOOK_RETURN(WWHD_ADDR_daBb_Execute, kargaroc_post, (void* p)) {
    if (p == 0) return;
    int fighting = U8(p, 0x453) == 3;
    if (homing(p, fighting && U8(p, 0x465) == 6)) aim_at_link(p, 0x468, 100.0f);
    if (fighting && U8(p, 0x465) == 4) cap_timer(p, 0x496, 6); /* 10-25: next dive */
}

/* ChuChu: action 2 attacking; 0x20 about to leap, 0x21 in the air */
WWHD_HOOK_RETURN(WWHD_ADDR_daCC_Execute, chuchu_post, (void* p)) {
    if (p == 0) return;
    int attack = U8(p, 0x3FC) == 2;
    if (homing(p, attack && U8(p, 0x3FD) == 0x21)) home_leap(p, 0x800, 18.0f, 28.0f);
    if (attack && U8(p, 0x3FD) == 0x20) cap_timer(p, 0x456, 4); /* 10 */
}

/* Armos: action 0; mode 6 hopping, 7 landed */
WWHD_HOOK_RETURN(WWHD_ADDR_daAM_Execute, armos_post, (void* p)) {
    if (p == 0) return;
    int awake = U8(p, 0x3E0) == 0;
    if (homing(p, awake && U8(p, 0x3E1) == 6)) {
        home_leap(p, 0x600, 22.0f, 38.0f);
        S16(p, 0x3F6) = ((fopAc_ac_c*)p)->current.angle.y;
    }
    if (awake && U8(p, 0x3E1) == 7) cap_timer(p, 0x3E4, 3); /* 10: between hops */
}

/* Armos Knight: action 0; mode 5 charging */
WWHD_HOOK_RETURN(WWHD_ADDR_daAM2_Execute, armos_knight_post, (void* p)) {
    if (p == 0) return;
    if (homing(p, U8(p, 0x3E8) == 0 && U8(p, 0x3E9) == 5)) {
        fopAc_ac_c* actor = (fopAc_ac_c*)p;
        S16(p, 0x462) = angle_to_link(p); /* the game turns him to this */
        if (actor->speedF > 0.0f) actor->speedF = 13.0f; /* 9 */
    }
}

/* Bubble: step 13 chasing. The game already steers it; make it quicker */
WWHD_HOOK_RETURN(WWHD_ADDR_daBL_Execute, bubble_post, (void* p)) {
    if (p == 0) return;
    int chase = S16(p, 0x422) == 13;
    attack_begin(p, chase && link_within(p, 260.0f));
    feint_now(p);
    if (aiming(p, chase) && ((fopAc_ac_c*)p)->speedF > 0.0f) {
        ((fopAc_ac_c*)p)->speedF = 14.0f; /* 10 */
    }
}

/* Boko Baba: mode 2 waiting, 3 biting. The bite only becomes dangerous on exactly frame 27 */
WWHD_HOOK(WWHD_ADDR_daBO_Execute, baba_pre, (void* p)) {
    set_frames(p, s_baba_frames);
}
WWHD_HOOK_RETURN(WWHD_ADDR_daBO_Execute, baba_post, (void* p)) {
    if (p == 0) return;
    int up = U8(p, 0x3E0) == 0;
    if (homing(p, up && U8(p, 0x3E1) == 3)) S16(p, 0x46A) = angle_to_link(p);
    if (up && U8(p, 0x3E1) == 2) cap_timer(p, 0x484, 10); /* 30-60 */
}

/* Rat: action 1, mode 21 leaping */
WWHD_HOOK_RETURN(WWHD_ADDR_daNZ_Execute, rat_post, (void* p)) {
    if (p == 0) return;
    if (homing(p, U8(p, 0x3D8) == 1 && U8(p, 0x3D9) == 21)) home_leap(p, 0x800, 25.0f, 45.0f);
}

/* Morth: action 1; mode 11 leaping, 12 landed */
WWHD_HOOK_RETURN(WWHD_ADDR_daKS_Execute, morth_post, (void* p)) {
    if (p == 0) return;
    int attack = U8(p, 0x547) == 1;
    if (homing(p, attack && U8(p, 0x548) == 11)) home_leap(p, 0x800, 20.0f, 34.0f);
    if (attack && U8(p, 0x548) == 12) cap_timer(p, 0x568, 8); /* 20-40 */
}

/* Magtail: action 1 fighting; mode 0 circling, 1 lunging */
WWHD_HOOK_RETURN(WWHD_ADDR_daMt_Execute, magtail_post, (void* p)) {
    if (p == 0) return;
    int fighting = U8(p, 0x570) == 1;
    u8* hio = (u8*)&WWHD_GAME_DATA(0x10465870, u8);
    s16 frame = S16(p, 0xD1E);
    int lunge = fighting && U8(p, 0x571) == 1;
    if (homing(p, lunge) && frame >= S16(hio, 0x38) && frame <= S16(hio, 0x3E)) {
        F32(p, 0x598) = s_link->current.pos.x;
        F32(p, 0x5A0) = s_link->current.pos.z;
    }
    if (fighting && U8(p, 0x571) == 0) cap_timer(p, 0x572, 12);
}

/* Octorok: spits sooner. Its rocks fly straight, so you can still reflect them */
WWHD_HOOK_RETURN(WWHD_ADDR_daOQ_Execute, octorok_post, (void* p)) {
    if (p != 0 && U8(p, 0x3DF) == 10 && U8(p, 0x3E0) == 3) cap_timer(p, 0x3E6, 25); /* 60-200 */
}

/* Peahat (type 0): mode 1 resting, 4 charging. Seahat (type 1): shorter waits */
WWHD_HOOK_RETURN(WWHD_ADDR_daPH_Execute, peahat_post, (void* p)) {
    if (p == 0 || U8(p, 0x45B) != 0) return;
    if (U8(p, 0x45A) == 0) {
        if (homing(p, S16(p, 0x462) == 4)) S16(p, 0x46E) = angle_to_link(p);
        if (S16(p, 0x462) == 1) cap_timer(p, 0x480, 20); /* 60-120 */
    } else {
        cap_timer(p, 0x48E, 25); /* 60 */
    }
}

/* Gyorg: already steers at you; circles for less time (modes 1 and 6) */
WWHD_HOOK_RETURN(WWHD_ADDR_daGyExecute, gyorg_post, (void* p)) {
    if (p == 0) return;
    s32 mode = BK_FIELD(p, s32, 0x3CC);
    if ((mode == 1 || mode == 6) && BK_FIELD(p, s32, 0xA30) > 45) BK_FIELD(p, s32, 0xA30) = 45;
}

/* ---- Boss feints ---- */

/* Is this the moment to throw off Link's timing? `windup`: getting ready to strike. True once,
   `after` seconds into about one windup in five. Never in a cutscene or on a dying boss */
static int boss_feint(void* p, int windup, f32 after) {
    foe_t* f = windup ? foe_get(p) : foe_find(p);
    if (f == 0) {
        return 0;
    }
    if (!windup || s_link == 0 || ((fopAc_ac_c*)p)->health <= 0 ||
        *(wwhd_play_get() + WWHD_PLAY_EVENT_RUNNING_OFFSET) != 0) {
        f->active = 0;
        f->feint = 0;
        return 0;
    }
    if (!f->active) {
        f->active = 1;
        f->windup = 0.0f;
        f->feint = percent(FEINT_CHANCE);
    }
    f->windup += (f32)wwhd_logic_dt();
    return f->feint && f->windup >= after;
}

/* Bosses whose swing is an animation: hold it */
static void boss_hold(void* p, int windup, f32 after) {
    if (boss_feint(p, windup, after)) {
        feint_now(p);
    }
}

/* Bosses that wait on a timer before striking (30ths of a second): make it late or early */
static void boss_timer(void* p, int windup, int timer, int late, int early) {
    if (boss_feint(p, windup, 0.0f)) {
        foe_find(p)->feint = 0;
        s16 left = BK_FIELD(p, s16, timer);
        if (percent(50)) {
            BK_FIELD(p, s16, timer) = (s16)(left + late);
        } else if (left > early + 6) {
            BK_FIELD(p, s16, timer) = (s16)(left - early);
        }
    }
}

/* Gohma: jab and punch, the claw drawn back */
WWHD_HOOK_RETURN(WWHD_ADDR_daBtd_Execute, gohma_post, (void* p)) {
    if (p != 0) {
        boss_hold(p, BK_FIELD(p, s16, 0x40C) == 1 && BK_FIELD(p, u8, 0x410) <= 1 &&
                     BK_FIELD(p, s16, 0x40E) == 1, 0.15f);
    }
}
/* Kalle Demos: a vine standing up, about to fall */
WWHD_HOOK_RETURN(WWHD_ADDR_daBmdfoot_Execute, kalle_post, (void* p)) {
    if (p != 0) {
        /* the vines have no health of their own */
        s8 health = ((fopAc_ac_c*)p)->health;
        ((fopAc_ac_c*)p)->health = 1;
        boss_timer(p, BK_FIELD(p, s16, 0x3D6) == 1 && BK_FIELD(p, s16, 0x3D8) == 3, 0x3DC, 20, 25);
        ((fopAc_ac_c*)p)->health = health;
    }
}
/* Helmaroc King: beak drawn back */
WWHD_HOOK_RETURN(WWHD_ADDR_daBdk_Execute, helmaroc_post, (void* p)) {
    if (p != 0) {
        boss_hold(p, BK_FIELD(p, s16, 0x3DA) == 5 && BK_FIELD(p, s16, 0x3DC) == 2, 0.25f);
    }
}
/* Gohdan: a hand raised to slam, or about to sweep */
WWHD_HOOK_RETURN(WWHD_ADDR_daBst_Execute, gohdan_post, (void* p)) {
    if (p != 0) {
        s16 action = BK_FIELD(p, s16, 0x130A);
        s16 state = BK_FIELD(p, s16, 0x130E);
        int slam = action == 10 && state == 3;
        boss_hold(p, slam || (action == 13 && state == 1), slam ? 0.5f : 0.2f);
    }
}
/* Molgera: mouth opening */
WWHD_HOOK_RETURN(WWHD_ADDR_bwd_execute, molgera_post, (void* p)) {
    if (p != 0) {
        boss_hold(p, BK_FIELD(p, s16, 0x1B32) == 5 && BK_FIELD(p, s16, 0x1B34) == 1, 0.3f);
    }
}
/* ---- Phantom ambush ---- */

/* The copies Phantom Ganon makes of himself in his own fight: they float at Link's height,
   go through walls, never touch the ground or water, and vanish at one hit. Alone they'd
   make one pass and be gone; here they keep after Link until the time is up. */
static f32 s_ambush_left = 0.0f; /* seconds they stay; 0 = leave now */
static int s_ambush_seen = 0;    /* they have finished loading */

WWHD_GAME_INFO_MEMBER(0x5CD8);   /* what Link is doing, as flags */
#define PHANTOM_LEADER 0x10463D30 /* the real one, whom the copies watch */
static u32 s_status_was = 0;
static u32 s_leader_was = 0;
static int s_copy_now = 0;
static int s_copy_hits[2];
static f32 s_copy_safe[2];       /* seconds until he can be hit again: one swing counts once */
static f32 s_ambush_damage = 0.0f; /* 0 = not read yet */
static f32 s_copy_pos[2][3];     /* kept here: at 60 fps the game puts them back every other step */
static int s_copy_placed[2];     /* 0 = not appeared yet */
static f32 s_copy_sword[2][3];   /* where the sword was when last looked at */
static f32 s_copy_reach[2];      /* how far in front of him it passes */
static f32 s_copy_spin[2];       /* seconds into this spin */
static int s_copy_swinging[2];
static f32 s_copy_turn = 0.0f;   /* seconds until anyone may spin */
WWHD_GAME_FUNC(0x025162A4, s32, game_was_hit, (void* collider));
WWHD_GAME_FUNC(0x02134108, void, game_phantom_anim, (void* phantom, s32 anim, f32 blend, s32 loop, f32 rate, s32 sound));

/* Any hit makes the game wipe a copy out at once. So the game is kept from looking until
   the last one, and the hits are counted here */
static void copy_hits(void* p) {
    int i = *(u32*)((u8*)p + 0x04) == s_copies[1];
    s_copy_safe[i] -= (f32)wwhd_logic_dt();
    if (s_copy_safe[i] <= 0.0f && s_copy_hits[i] < AMBUSH_HITS && game_was_hit((u8*)p + 0xB2C)) {
        s_copy_hits[i]++;
        s_copy_safe[i] = 0.25f;
        game_sound_start(0x2803);            /* sword on flesh */
        game_sound_start(0x493F);            /* and his grunt */
        BK_FIELD(p, s16, 0x5EC) = 7;         /* he shakes */
    }
    BK_FIELD(p, s16, 0x5E2) = s_copy_hits[i] < AMBUSH_HITS ? 3 : 0; /* mNoDamageTimer */
}

/* For the length of a copy's own update: he is his own leader (there may be no other), and
   Link seems to be on the boat, which stops him taking over the camera */
WWHD_HOOK(WWHD_ADDR_daFganon_Execute, phantom_pre, (void* p)) {
    s_copy_now = p != 0 && is_copy(p);
    if (!s_copy_now) {
        return;
    }
    u32* status = (u32*)(wwhd_play_get() + WWHD_GAME_INFO_OFFSET(0x5CD8));
    s_status_was = *status;
    *status |= 0x10000;
    s_leader_was = WWHD_GAME_DATA(PHANTOM_LEADER, u32);
    WWHD_GAME_DATA(PHANTOM_LEADER, u32) = (u32)p;
    set_anim_rate(p, ANIM_MULTIPLIER);
    copy_hits(p);
}

/* Where he appears: well away from Link and in front of him, so he is seen coming */
static void copy_place(int i) {
    int angle = s_link->shape_angle.y + (i ? -0x1000 : 0x1000);
    s_copy_pos[i][0] = s_link->current.pos.x + approx_sin(angle) * AMBUSH_DISTANCE;
    s_copy_pos[i][1] = s_link->current.pos.y + 30.0f;
    s_copy_pos[i][2] = s_link->current.pos.z + approx_sin(angle + 0x4000) * AMBUSH_DISTANCE;
    s_copy_placed[i] = 1;
}

/* What one spin costs Link, in quarter hearts */
static int ambush_cost(void) {
    return (int)(s_ambush_damage * 4.0f + 0.5f);
}

static void copy_step(void* p) {
    fopAc_ac_c* actor = (fopAc_ac_c*)p;
    s16* action = &BK_FIELD(p, s16, 0x5BA); /* 10 = appear, glide in and spin; 2 = vanish */
    s16* mode = &BK_FIELD(p, s16, 0x5BC);
    f32 sec = (f32)wwhd_logic_dt();
    f32 dt = clampf(sec * 30.0f, 0.2f, 1.0f);
    int me = *(u32*)((u8*)p + 0x04) == s_copies[1];
    f32* pos = s_copy_pos[me];
    s_ambush_seen = 1;
    actor->actor_status &= ~0x80u; /* keep moving while off screen */
    if (actor->health <= 0) {
        actor->max_health = 1; /* the game gives copies none; the stamina rules look at it */
        actor->health = 1;
    }
    if (s_ambush_damage <= 0.0f) {
        s_ambush_damage = clampf((f32)wwhd_config_float("phantom_damage", AMBUSH_DAMAGE), 0.5f, 4.0f);
    }
    BK_FIELD(p, u8, 0xC70) = 1; /* the real cost is worked out when it lands: ambush_cost */
    int beaten = s_copy_hits[me] >= AMBUSH_HITS;
    int swinging = *action == 10 && *mode == 3;
    if (BK_FIELD(p, s8, 0x8C1) != 0) {
        BK_FIELD(p, u32, 0xB2C + 0x2C) |= 1; /* the game lets Link walk and roll through copies */
    }
    int aimed = homing(p, swinging);
    if (s_link == 0) {
        return;
    }
    if (s_copy_swinging[me] && !swinging) {
        s_copy_turn = (f32)idle(AMBUSH_TURNS, 45) / 30.0f;
        if (*action == 2 && *mode == 0 && s_ambush_left > 0.0f && !beaten) {
            /* The game has a copy vanish after its one spin: go on chasing instead */
            *action = 10;
            *mode = 2;
            game_phantom_anim(p, 10, 4.0f, 2, 1.0f, -1);
        }
    }
    s_copy_swinging[me] = swinging;
    if (*action != 10 || *mode < 2) {
        return;
    }
    if (!s_copy_placed[me]) {
        copy_place(me);
    }
    f32 dx = s_link->current.pos.x - pos[0];
    f32 dz = s_link->current.pos.z - pos[2];
    f32 far = root(dx * dx + dz * dz);
    if (beaten || (s_ambush_left <= 0.0f && !swinging)) {
        *action = 2;
        *mode = 0;
        return;
    }
    actor->current.pos.x = pos[0];
    actor->current.pos.y = pos[1];
    actor->current.pos.z = pos[2];
    if (swinging && !aimed) {
        return; /* dodged */
    }
    turn_limited(actor, game_atan2s(dx, dz), (int)(0x900 * dt));
    /* The sword goes round him in a wide circle, and anyone closer than that is missed. So he
       keeps Link right on the circle */
    f32 out = far > 1.0f ? far : 1.0f;
    s_copy_spin[me] = swinging ? s_copy_spin[me] + sec : 0.0f;
    f32* sword = &BK_FIELD(p, f32, 0xD74);
    f32* seen = s_copy_sword[me];
    if (swinging && BK_FIELD(p, u8, 0x8B8) != 0 &&
        (sword[0] != seen[0] || sword[1] != seen[1] || sword[2] != seen[2])) { /* at 60 fps: every other step */
        f32 ox = sword[0] - pos[0];
        f32 oz = sword[2] - pos[2];
        f32 ahead = (ox * dx + oz * dz) / out;
        if (ahead > 0.5f * root(ox * ox + oz * oz)) { /* passing Link's side */
            s_copy_reach[me] = clampf(ahead, 100.0f, 320.0f);
            if (s_copy_spin[me] >= 0.2f && far < s_copy_reach[me] + 90.0f) {
                /* Not dodged, and the blade is on its way through him: see that it lands */
                sword[0] = s_link->current.pos.x;
                sword[1] = s_link->current.pos.y + AMBUSH_SWORD;
                sword[2] = s_link->current.pos.z;
            }
        }
        seen[0] = sword[0];
        seen[1] = sword[1];
        seen[2] = sword[2];
    }
    /* Between spins he comes close enough for Link to hit him, and never backs away */
    f32 gap = far - (swinging || s_copy_reach[me] < AMBUSH_REST ? s_copy_reach[me] : AMBUSH_REST);
    f32 step = clampf(far * 0.04f, AMBUSH_SPEED, AMBUSH_SPEED_FAR) * dt; /* faster than Link: only a dodge shakes him off */
    step = clampf(gap, swinging ? -0.5f * AMBUSH_SPEED * dt : 0.0f, step);
    pos[0] += dx / out * step;
    pos[2] += dz / out * step;
    f32 up = s_link->current.pos.y + 30.0f - pos[1];
    f32 climb = AMBUSH_CLIMB * (far > 900.0f ? 2.0f : 1.0f) * dt;
    pos[1] += clampf(up, -climb, climb); /* jumps, stairs, hills, ledges */
    actor->current.pos.x = pos[0];
    actor->current.pos.y = pos[1];
    actor->current.pos.z = pos[2];
    if (!swinging) {
        /* He spins once this point is within 270 of him: as soon as his sword can reach */
        int now = far < s_copy_reach[me] + 60.0f && s_copy_turn <= 0.0f && !s_copy_swinging[!me];
        BK_FIELD(p, f32, 0x5C0) = pos[0];
        BK_FIELD(p, f32, 0x5C4) = pos[1] + (now ? 0.0f : 5000.0f);
        BK_FIELD(p, f32, 0x5C8) = pos[2];
    }
}

/* Phantom Ganon himself: appeared beside Link, about to spin */
WWHD_HOOK_RETURN(WWHD_ADDR_daFganon_Execute, phantom_post, (void* p)) {
    if (s_copy_now) {
        s_copy_now = 0;
        *(u32*)(wwhd_play_get() + WWHD_GAME_INFO_OFFSET(0x5CD8)) = s_status_was;
        WWHD_GAME_DATA(PHANTOM_LEADER, u32) = s_leader_was;
        copy_step(p);
        return;
    }
    if (p != 0) {
        boss_timer(p, BK_FIELD(p, s16, 0x5BA) == 7 && BK_FIELD(p, s16, 0x5BC) == 2, 0x5D8, 12, 10);
    }
}
/* Puppet Ganon: tail winding up; as a spider, hanging before the drop. The snake never stops to strike */
WWHD_HOOK_RETURN(WWHD_ADDR_daBgn_Execute, puppet_post, (void* p)) {
    if (p != 0) {
        boss_hold(p, BK_FIELD(p, s16, 0x14EB4) == 3 && BK_FIELD(p, s16, 0x14EB6) == 1 &&
                     BK_FIELD(p, s16, 0x14F18) > 80, 0.2f);
    }
}
WWHD_HOOK_RETURN(WWHD_ADDR_daBgn2_Execute, spider_post, (void* p)) {
    if (p != 0) {
        s16 mode = BK_FIELD(p, s16, 0x604);
        boss_timer(p, BK_FIELD(p, s16, 0x602) == 1 && (mode == 1 || mode == 2) &&
                      BK_FIELD(p, s16, 0x620) > 10, 0x620, 12, 8);
    }
}
/* Ganondorf: the first swing of a combo, and the alternate swings */
WWHD_HOOK_RETURN(WWHD_ADDR_daGnd_Execute, ganondorf_post, (void* p)) {
    if (p != 0) {
        s16 action = BK_FIELD(p, s16, 0x3EA);
        s16 mode = BK_FIELD(p, s16, 0x3EC);
        boss_hold(p, (action == 1 && (mode == 1 || mode == 6)) ||
                     (action == 2 && (mode == 5 || mode == 6)), 0.15f);
    }
}

/* Poe: action 1; mode 34 lunging, 38 resting. Jalhalla's small Poes are left alone */
static unsigned long long s_jalhalla_step = 0;
WWHD_HOOK_RETURN(WWHD_ADDR_daBPW_Execute, jalhalla_post, (void* p)) {
    s_jalhalla_step = wwhd_logic_step() + 1;
    if (p != 0) { /* breathing in, before the fire */
        boss_timer(p, BK_FIELD(p, s16, 0x562) == 0x29, 0x56A, 20, 12);
    }
}
static u32 s_ghosts[4]; /* the Poes this mod brought, by process number */
static int s_ghost_next = 0;
WWHD_GAME_FUNC(0x0244A4A8, void, game_drop_lantern, (void* poe));

/* A Poe can't be touched until light falls on it, and most of the game has no light to
   use. So one this mod brought turns solid when Link swings at it, just as if it had been
   lit: solid for 12 seconds, then a ghost again */
static void ghost_touch(void* p) {
    u32 id = BK_FIELD(p, u32, 0x04);
    if (id == 0 || id == 0xFFFFFFFFu ||
        (id != s_ghosts[0] && id != s_ghosts[1] && id != s_ghosts[2] && id != s_ghosts[3])) {
        return;
    }
    s16 mode = S16(p, 0x484);
    if (s_link == 0 || U8(p, 0x45A) != 0 || S16(p, 0x482) != 0 || mode == 27 || mode == 28 ||
        S16(p, 0x462) == -1 || S16(p, 0x49E) != 0 || ((fopAc_ac_c*)p)->health <= 0) {
        return; /* solid already, attacking, or still appearing */
    }
    s32 proc = BK_FIELD(s_link, s32, 0x65F0);
    f32 dy = ((fopAc_ac_c*)p)->current.pos.y - s_link->current.pos.y;
    if (proc < 0x41 || proc > 0x5E || dy > 300.0f || dy < -200.0f || !link_within(p, 260.0f)) {
        return;
    }
    game_drop_lantern(p);
    S16(p, 0x4B6) = 255;                 /* fully visible */
    S16(p, 0x4AA) = 0;
    U8(p, 0x45A) = 1;                    /* solid */
    BK_FIELD(p, u32, 0x7D8) |= 2;        /* and can be hit, */
    BK_FIELD(p, u32, 0x76C) = 0xFF3DFEFF; /* by anything */
    S16(p, 0x484) = 100;
}

WWHD_HOOK_RETURN(WWHD_ADDR_pw_execute, poe_post, (void* p)) {
    if (p != 0) {
        ghost_touch(p);
    }
    if (p == 0 || (s_jalhalla_step != 0 && wwhd_logic_step() - s_jalhalla_step + 2 < 30)) return;
    int attack = S16(p, 0x482) == 1;
    if (homing(p, attack && S16(p, 0x484) == 34)) S16(p, 0x4A8) = angle_to_link(p);
    cap_timer(p, 0x498, 25); /* 70-140 */
}

/* Stalfos: action 5. 1/2, 6/7 and 100 are mace swings; 3 and 8 rest */
WWHD_HOOK(WWHD_ADDR_daSt_Execute, stalfos_pre, (void* p)) {
    set_frames(p, s_stalfos_frames);
}
WWHD_HOOK_RETURN(WWHD_ADDR_daSt_Execute, stalfos_post, (void* p)) {
    if (p == 0) return;
    int fighting = S16(p, 0x3E2) == 5;
    int b = (s8)U8(p, 0x3E4);
    int swing = b == 1 || b == 2 || b == 6 || b == 7 || b == 100;
    attack_begin(p, fighting && swing);
    feint_now(p);
    if (fighting && (b == 1 || b == 6)) {
        aiming(p, 0); /* a dodge this early doesn't count */
        if (s_link != 0) turn_limited((fopAc_ac_c*)p, angle_to_link(p), TRACK_TURN_RATE);
    } else if (aiming(p, fighting && swing)) {
        turn_limited((fopAc_ac_c*)p, angle_to_link(p), TRACK_TURN_RATE);
    }
    if (fighting && (b == 3 || b == 8)) cap_timer(p, 0x408, 20); /* 30-80 */
}

/* Mothula: action 3, state 34 diving */
WWHD_HOOK_RETURN(WWHD_ADDR_daGM_Execute, mothula_post, (void* p)) {
    if (p == 0) return;
    if (homing(p, U8(p, 0x3EC) == 3 && S16(p, 0x3F8) == 34)) {
        turn_limited((fopAc_ac_c*)p, angle_to_link(p), 0x300);
    }
}

/* Wizzrobe: action 0, mode 3 charging its spell */
WWHD_HOOK_RETURN(WWHD_ADDR_daWZ_Execute, wizzrobe_post, (void* p)) {
    if (p != 0 && U8(p, 0x468) == 0 && U8(p, 0x469) == 3) cap_timer(p, 0x4F0, 45); /* 90 */
}

/* Floormaster: its grab scene waits for exact frames, so keep it at normal speed */
WWHD_HOOK(WWHD_ADDR_daFmExecute, floormaster_pre, (void* p)) {
    set_anim_rate(p, 1.0f);
}

/* ---- Keese from defeated enemies, and worse ---- */

WWHD_GAME_FUNC(0x025D5834, u32, game_create_actor,
               (s32 name, u32 params, f32* pos, s32 room, s16* angle, f32* scale, s32 arg, void* made));
static f32 s_spawn_pos[3];
static s16 s_spawn_angle[4];

static u32 spawn(fopAc_ac_c* from, int name, u32 params, int angle, f32 out, f32 up, int tilt) {
    s_spawn_pos[0] = from->current.pos.x + approx_sin(angle) * out;
    s_spawn_pos[1] = from->current.pos.y + up;
    s_spawn_pos[2] = from->current.pos.z + approx_sin(angle + 0x4000) * out;
    s_spawn_angle[0] = (s16)tilt;
    s_spawn_angle[1] = (s16)angle;
    s_spawn_angle[2] = 0;
    return game_create_actor(name, params, s_spawn_pos, from->current.roomNo, s_spawn_angle, 0, -1, 0);
}

/* Is Link carrying a sword? The first visit to the Forsaken Fortress has to stay winnable */
static int has_sword(void) {
    u8 sword = *(u8*)(WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32) + WWHD_OFFSET_save_info + 0x0E);
    return sword != 0 && sword != 0xFF;
}

static int at_sea(void);

/* The puff of smoke every defeated enemy leaves. Some leave several: only the first counts */
WWHD_HOOK(WWHD_ADDR_fopAcM_createDisappear, defeated, (fopAc_ac_c* actor)) {
    if (actor == 0 || s_link == 0 || actor->group != ACTOR_GROUP_ENEMY ||
        actor_name(actor) == 0xD7 || actor_name(actor) == 0xD4 || is_boss(actor) || s_boss_near > 0.0f) {
        return;
    }
    for (int i = 0; i < 16; i++) {
        if (s_dead[i] == (void*)actor) {
            return;
        }
    }
    s_dead[s_dead_next] = actor;
    s_dead_next = (s_dead_next + 1) % 16;

    int roll = roll_100();
    if (roll < DARKNUT_CHANCE) {
        if (s_knights < BIG_LIMIT && has_sword() && !at_sea()) {
            /* No path, no switch. The three kinds: armor alone; helmet and shield; and the
               Mighty Darknut with helmet, shield and cape (carried in the tilt) */
            static const u8 kinds[3] = {0, 3, 5};
            spawn(actor, 0xBF, 0xFFFFFF00u | (u32)(roll_100() % 6) << 4, 0, 0.0f, 20.0f, kinds[roll_100() % 3] << 5);
            s_knights++;
            s_knights_now++;
        }
        return;
    }
    roll -= DARKNUT_CHANCE;
    if (roll < POE_CHANCE) {
        if (s_poes < BIG_LIMIT && has_sword()) {
            /* No path, usual sight, lantern color 0-5 */
            s_ghosts[s_ghost_next] = spawn(actor, 0xD4, 0xFFFF0000u | (u32)(roll_100() % 6) << 9, 0, 0.0f, 40.0f, 0);
            s_ghost_next = (s_ghost_next + 1) % 4;
            s_poes++;
            s_poes_now++;
        }
        return;
    }
    roll -= POE_CHANCE;
    if (roll >= FIRE_KEESE_CHANCE + KEESE_CHANCE) {
        return;
    }
    /* No path, no switch, sees far (3), attacks at once (3); 0x80 = on fire */
    int fire = roll < FIRE_KEESE_CHANCE;
    if (s_keese >= KEESE_LIMIT) {
        return;
    }
    s_keese++;
    s_keese_now++;
    spawn(actor, 0xD7, fire ? 0xFFFF8303u : 0xFFFF0303u, 0x2000, 40.0f, 90.0f, 0);
}

/* ---- Stamina ---- */

static f32 s_stamina = 100.0f;
static f32 s_max = STAMINA_FIRST; /* a full wheel */
static f32 s_hearts = 0.0f;      /* 0 with 3 hearts, 1 with all 20 */
static int s_tier = 0;           /* color: 3-8 hearts green, 9-14 blue, 15-19 red, 20 gold */
static f32 s_rest = 0.0f;       /* seconds until it refills */
static f32 s_wheel_show = 0.0f; /* seconds the full wheel stays up */
static f32 s_blink = 0.0f;
static int s_tired = 0;
static f32 s_out = 0.0f;        /* seconds until he's over it */
static const f32 s_tier_delay[4] = TIER_DELAY;
static const f32 s_tier_refill[4] = TIER_REFILL;
static const f32 s_tier_speed[4] = TIER_TIRED_SPEED;

/* What a move costs now. More hearts, a higher price: the bigger wheel still
   gives more of everything, but not without end */
static f32 price(f32 base) {
    return base * (1.0f + COST_GROWTH * s_hearts);
}
static f32 block_price(void) {
    return COST_BLOCK * (1.0f + BLOCK_GROWTH * s_hearts);
}
static s32 s_last_proc = -1;
static f32 s_move_cost = 0.0f;  /* of the moves Link started since the last step */
static int s_hud_ready = 0;

/* Cost of starting one of Link's moves */
static f32 move_cost(s32 proc) {
    switch (proc) {
    case 0x1E: case 0x21:
        return COST_ROLL;
    case 0x0A: case 0x22:
        return COST_HOP;
    case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46:
    case 0x47: case 0x48: case 0x49: case 0x4A:
        return COST_SWORD;
    case 0x55: case 0x56:
        return COST_SPIN;
    case 0x5B:
        return COST_JUMP_ATTACK;
    case 0x51: case 0x53:
        return s_max * HAMMER_SHARE / price(1.0f);
    case 0x4B: case 0x4C: case 0x4E: case 0x50:
        return COST_HEAVY_WEAPON;
    case 0x71:
        return COST_THROW;
    case 0x92:
        return COST_LEAF;
    case 0x77:
        return COST_ROPE;
    }
    return 0.0f;
}

/* Things Link holds: his item, and what he carries */
#define KEEP_EQUIP 0x6594
#define KEEP_GRAB  0x65A4

/* Every one of Link's moves starts here, even the same one twice in a row */
WWHD_HOOK(WWHD_ADDR_daPy_lk_c__commonProcInit, move_start, (void* self, s32 proc)) {
    if (self == (void*)s_link) {
        void* held = BK_FIELD(self, void*, KEEP_GRAB);
        int bomb = proc == 0x71 && held != 0 && actor_name((fopAc_ac_c*)held) == 0x126;
        s_move_cost += bomb ? COST_BOMB : move_cost(proc);
        if (proc == 0x58 && !s_tired && s_combat > 0.0f) {
            /* Holding the button for a spin swings once first: give that one back */
            s_stamina = s_stamina + price(COST_SWORD) < s_max ? s_stamina + price(COST_SWORD) : s_max;
        }
    }
}

/* Items are paid for when they leave his hand, not when he takes them out. At sea they're free */
static f32 s_boom_wait = 0.0f;
static int s_shot_before = 0;

static int at_sea(void) {
    s32 proc = BK_FIELD(s_link, s32, 0x65F0);
    return proc >= 0x86 && proc <= 0x91;
}

WWHD_HOOK(WWHD_ADDR_daPy_lk_c__throwBoomerang, boomerang_thrown, (void* self)) {
    if (self == (void*)s_link && s_combat > 0.0f && !at_sea()) {
        s_move_cost += COST_BOOMERANG;
        if (s_boss_near <= 0.0f) {
            s_boom_wait = BOOMERANG_WAIT;
        }
    }
}

WWHD_HOOK(WWHD_ADDR_daArrow_c__arrowShooting, arrow_shot, (u8* arrow)) {
    if (s_link != 0 && arrow != 0 && arrow[0x3AC] == 0 && !at_sea()) { /* not one of Zelda's */
        s_move_cost += COST_ARROW;
    }
}

/* The hookshot has no throw of its own: it is fired when its state turns to 1 */
static void hookshot_watch(void) {
    void* item = BK_FIELD(s_link, void*, KEEP_EQUIP);
    int shot = item != 0 && actor_name((fopAc_ac_c*)item) == 0xA9 && BK_FIELD(item, u32, 0xB0) == 1;
    if (shot && !s_shot_before && !at_sea()) {
        s_move_cost += COST_HOOKSHOT;
    }
    s_shot_before = shot;
}

static int on_foot(s32 proc);

/* Out of stamina, Link's top speed is halved for the length of the game's own speed sum */
static f32 s_top_speed = -1.0f;

WWHD_HOOK(WWHD_ADDR_daPy_lk_c__setNormalSpeedF, slow_pre, (void* self)) {
    s_top_speed = -1.0f;
    if (s_tired && self == (void*)s_link && on_foot(BK_FIELD(self, s32, 0x65F0))) {
        s_top_speed = BK_FIELD(self, f32, 0x3C4); /* mMaxNormalSpeed */
        BK_FIELD(self, f32, 0x3C4) = s_top_speed * s_tier_speed[s_tier];
    }
}
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__setNormalSpeedF, slow_post, (void* self)) {
    if (s_top_speed >= 0.0f) {
        BK_FIELD(self, f32, 0x3C4) = s_top_speed;
        s_top_speed = -1.0f;
    }
}

/* At half speed and below, the game moves Link by the steps of his walking animation, which
   is far slower than the speed it worked out. 0 here means "use the speed" */
static f32 s_foot_share = -1.0f;

WWHD_HOOK(WWHD_ADDR_daPy_lk_c__posMoveFromFootPos, stride_pre, (void* self)) {
    s_foot_share = -1.0f;
    if (s_tired && s_tier_speed[s_tier] < 1.0f && self == (void*)s_link && on_foot(BK_FIELD(self, s32, 0x65F0))) {
        s_foot_share = BK_FIELD(self, f32, 0x69F0);
        BK_FIELD(self, f32, 0x69F0) = 0.0f;
    }
}
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__posMoveFromFootPos, stride_post, (void* self)) {
    if (s_foot_share >= 0.0f) {
        BK_FIELD(self, f32, 0x69F0) = s_foot_share;
        s_foot_share = -1.0f;
    }
}

/* Out of stamina, Link stands as if low on hearts: "should he rest?" is asked with 1 heart showing.
   His real hearts are put straight back. */
static int s_real_life = -1;

WWHD_HOOK(WWHD_ADDR_daPy_lk_c__checkRestHPAnime, rest_pre, (void* self)) {
    s_real_life = -1;
    if (s_tired && self == (void*)s_link && dComIfGs_player_status_a.life > 4) {
        s_real_life = dComIfGs_player_status_a.life;
        dComIfGs_player_status_a.life = 4;
    }
}
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__checkRestHPAnime, rest_post, (void* self)) {
    (void)self;
    if (s_real_life >= 0) {
        dComIfGs_player_status_a.life = (u16)s_real_life;
        s_real_life = -1;
    }
}

/* Is A a roll or attack now (and not a ladder, a ledge, a swim...)? */
static int on_foot(s32 proc) {
    return (proc >= 0x02 && proc <= 0x0E) || (proc >= 0x17 && proc <= 0x18) ||
           (proc >= 0x1E && proc <= 0x25) || (proc >= 0x41 && proc <= 0x5C) ||
           proc == 0x65 || proc == 0x6D;
}

/* Bow, boomerang, hookshot, hammer, grappling hook, Deku Leaf, bombs. Potions still work */
static int physical_item(u8 item) {
    return item == 0x27 || item == 0x35 || item == 0x36 || item == 0x2D || item == 0x2F ||
           item == 0x33 || item == 0x25 || item == 0x34 || item == 0x31;
}

WWHD_GAME_INFO_MEMBER(0x5BBB); /* items on X, Y, R */

/* Buttons to ignore while Link is tired in a fight; worked out once a step */
static u32 s_block_mask = 0;
static unsigned long long s_link_step = 0; /* when Link was last updated */

static f32 s_numb = 0.0f;       /* seconds left after the shield breaks */
static f32 s_guard_age = 9.0f;  /* seconds since the shield went up */
static f32 s_parry_show = 0.0f;
static int s_guard_held = 0;
static int s_hurt = 0;          /* quarter hearts that came through a block */

WWHD_GAME_INFO_MEMBER(0x5BB7); /* what A does right now */

/* A is for something else (not the parry: that needs stamina too): a door, talking, picking up... */
static int a_is_free(void) {
    switch (*(wwhd_play_get() + WWHD_GAME_INFO_OFFSET(0x5BB7))) {
    case 0x01: case 0x02: case 0x04: case 0x06: case 0x07: case 0x09: case 0x0A: case 0x0B:
    case 0x10: case 0x11: case 0x13: case 0x16: case 0x19: case 0x1B: case 0x1C: case 0x26: case 0x27:
        return 1;
    }
    return 0;
}

/* Aiming the bow, boomerang or hookshot */
static int item_aim(s32 proc) {
    return proc == 0x94 || proc == 0x95 || proc == 0x80 || proc == 0x81 || proc == 0x83 || proc == 0x84;
}

/* The buttons that hold any of these items */
static u32 item_buttons(int boomerang_only) {
    static const u16 button[3] = {0x2000, 0x1000, 0x0010}; /* X, Y, R */
    u8* items = wwhd_play_get() + WWHD_GAME_INFO_OFFSET(0x5BBB);
    u32 found = 0;
    for (int i = 0; i < 3; i++) {
        if (boomerang_only ? items[i] == 0x2D : physical_item(items[i])) {
            found |= button[i];
        }
    }
    return found;
}

/* Only on the ground: in the air the Deku Leaf must open, on a rope or a ledge
   every button must work, and B must be able to put an aimed item away */
static u32 tired_buttons(void) {
    u32 block = s_numb > 0.0f ? 0x0040 : 0; /* ZR: shield */
    if (!s_tired) {
        return block; /* only his hands hurt: he can still attack and dodge */
    }
    int ground = on_foot(s_last_proc);
    if (ground) {
        block |= 0x4000; /* B: sword */
        if (!a_is_free()) {
            block |= 0x8000; /* A: roll, hop, jump attack */
        }
    }
    if ((ground && s_last_proc != 0x24) || item_aim(s_last_proc)) { /* 0x24: jumping off a ledge */
        block |= item_buttons(0);
    }
    return block;
}

static void stamina_input(wwhd_input_state* state) {
    /* A quick tap of the shield parries. Holding it or mashing it doesn't */
    int held = (state->buttons & 0x0040) != 0;
    if (held && !s_guard_held && s_guard_age > 0.6f && s_numb <= 0.0f && !s_tired) {
        s_guard_age = 0.0f;
    }
    s_guard_held = held;
    if (wwhd_logic_step() - s_link_step < 25) { /* Link is being updated: not in a menu */
        state->buttons &= ~s_block_mask;
    }
}

/* The game's own Hero Mode test, on the loaded save */
WWHD_GAME_FUNC(0x0271FC5C, s32, game_is_hero, (u32 manager));
WWHD_GAME_FUNC(0x027200D0, u32, game_hero_manager, (u32 save));

static int hero_mode(void) {
    u32 save = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    return save >= 0x10000 && game_is_hero(game_hero_manager(save + 0x12C0)) != 0;
}

static void spend_stamina(f32 amount) {
    if (!STAMINA_ON) {
        return;
    }
    s_stamina -= amount;
    s_rest = s_tier_delay[s_tier];
    s_wheel_show = 1.0f;
    if (s_stamina <= 0.0f) {
        s_stamina = 0.0f;
        s_tired = 1;   /* until s_out runs out */
        s_out = OUT_SECONDS;
    }
}

/* ---- Blocking ---- */

static int s_hit_power = 1;  /* of the last attack to reach Link */
static int s_hit_parry = 0;
static unsigned long long s_copy_struck = 0; /* when a phantom of the ambush last reached Link */
static u8* s_spl = 0;
static u8 s_spl_was = 0;

static u8* hit_owner(u8* collider) {
    u8* status = *(u8**)(collider + 0x44);
    return status == 0 ? 0 : *(u8**)(status + 0x0C);
}

/* "Does the shield stop this?" An unblockable attack borrows the game's own
   no-guard mark for the length of the question. */
WWHD_HOOK(WWHD_ADDR_dCcS_ChkShield, shield_pre, (u32 self, u32 at_obj, u32 tg_obj, u8* at, u8* tg)) {
    (void)self; (void)at_obj; (void)tg_obj;
    s_spl = 0;
    if (at == 0 || tg == 0 || s_link == 0 || hit_owner(tg) != (u8*)s_link) {
        return;
    }
    s_hit_power = at[0x14];
    s_hit_parry = s_guard_age < PARRY_SECONDS;
    s_copy_struck = is_copy(hit_owner(at)) ? wwhd_logic_step() : 0;
    foe_t* f = foe_find(hit_owner(at));
    if (f != 0 && f->actor != 0 && f->unblockable) {
        s_hit_parry = 0; /* can't be parried either: dodge it */
        s_spl = at + 0x6F;
        s_spl_was = *s_spl;
        *s_spl = 8;
    }
}
WWHD_HOOK_RETURN(WWHD_ADDR_dCcS_ChkShield, shield_post, (u32 self, u32 at_obj, u32 tg_obj, u8* at, u8* tg)) {
    (void)self; (void)at_obj; (void)tg_obj; (void)at; (void)tg;
    if (s_spl != 0) {
        *s_spl = s_spl_was;
        s_spl = 0;
    }
}

/* Link's shield just stopped a hit */
static void on_block(u8* link) {
    if (s_hit_parry) {
        s_parry_show = 0.8f; /* no damage, no stamina */
        return;
    }
    /* A block needs its full price. It stops half the damage; without enough
       stamina it stops nothing */
    f32 stopped = !s_tired && s_stamina >= block_price() ? BLOCK_NEGATES : 0.0f;
    if (s_tired) {
        s_stamina = 0.0f; /* the wait starts over */
    }
    spend_stamina(block_price());
    if (stopped <= 0.0f || (LAST_BLOCK_DISABLES && s_stamina <= 0.0f)) {
        /* The shield is disabled, and the game's own stagger follows */
        s_numb = NUMB_SECONDS;
        s_guard_age = 9.0f;
        BK_FIELD(link, s32, 0x69C0) = 1;
    }
    if ((BK_FIELD(link, u32, 0x3BC) & 1) != 0 || BK_FIELD(link, s16, 0x699E) != 0) {
        return; /* Magic Armor or a fairy's protection */
    }
    int full = s_hit_power * (hero_mode() ? 3 : 2);
    if (s_copy_struck != 0) {
        full = ambush_cost();
    }
    s_hurt += (int)((f32)full * (1.0f - stopped) + 0.49f);
}
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__procGuardSlip_init, block_post, (u8* link)) {
    on_block(link);
}
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__procCrouchDefenseSlip_init, crouch_block_post, (u8* link)) {
    on_block(link);
}

/* The game's own parry (the A prompt while locked on). It is offered when the enemy's
   mBtAttackType isn't 0, so that reads 0 for a heavy attack, or while Link is worn
   out, just while Link looks. A then rolls and hops as usual. */
static u8 s_offer[MAX_FOES];

static void parry_hide(void) {
    for (int i = 0; i < MAX_FOES; i++) {
        s_offer[i] = 0;
        if (s_foes[i].actor != 0 && (s_foes[i].unblockable ||
            ((s_tired || s_numb > 0.0f) && !is_boss((fopAc_ac_c*)s_foes[i].actor)))) {
            u8* type = &BK_FIELD(s_foes[i].actor, u8, 0x3C4);
            s_offer[i] = *type;
            *type = 0;
        }
    }
}
static void parry_restore(void) {
    for (int i = 0; i < MAX_FOES; i++) {
        if (s_offer[i] != 0 && s_foes[i].actor != 0) {
            BK_FIELD(s_foes[i].actor, u8, 0x3C4) = s_offer[i];
        }
        s_offer[i] = 0;
    }
}
WWHD_HOOK(WWHD_ADDR_daPy_lk_c__setSpecialBattle, prompt_pre, (void* self)) {
    (void)self;
    parry_hide();
}
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__setSpecialBattle, prompt_post, (void* self)) {
    (void)self;
    parry_restore();
}
WWHD_HOOK(WWHD_ADDR_daPy_lk_c__changeSpecialBattle, parry_pre, (void* self)) {
    (void)self;
    parry_hide();
}
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__changeSpecialBattle, parry_post, (void* self)) {
    (void)self;
    parry_restore();
}

static wwhd_hud_element s_line;

static void wheel_arc(u32 list, f32 cx, f32 cy, f32 radius, f32 thick, f32 amount, u32 rgba) {
    /* 48 short lines, clockwise from the top */
    int count = (int)(amount * 48.0f + 0.5f);
    for (int i = 0; i < count; i++) {
        int a0 = i * 0x10000 / 48 - 0x140; /* overlap hides the seams */
        int a1 = (i + 1) * 0x10000 / 48 + 0x140;
        f32 x0 = cx + approx_sin(a0) * radius, y0 = cy - approx_sin(a0 + 0x4000) * radius;
        f32 x1 = cx + approx_sin(a1) * radius, y1 = cy - approx_sin(a1 + 0x4000) * radius;
        s_line.kind = WWHD_HUD_LINE;
        s_line.anchor = WWHD_HUD_TOP_LEFT;
        s_line.x = x0;
        s_line.y = y0;
        s_line.w = x1 - x0;
        s_line.h = y1 - y0;
        s_line.size = 1.0f;
        s_line.thickness = thick;
        s_line.u1 = 1.0f;
        s_line.v1 = 1.0f;
        s_line.rgba = rgba;
        wwhd_hud_emit(list, &s_line);
    }
}

static f32 s_head[3];
static f32 s_spot[2];

static const u32 s_tier_color[4] = {0x5FE04CFF, 0x35A8FFFF, 0xFF4034FF, 0xFFD21CFF};

static void wheel_hud(u32 list) {
    if (s_wheel_show <= 0.0f) {
        return;
    }
    f32 x = 90.0f, y = 170.0f;
#if WHEEL_FOLLOWS_LINK
    s_head[0] = s_link->current.pos.x;
    s_head[1] = s_link->current.pos.y + 130.0f;
    s_head[2] = s_link->current.pos.z;
    if (wwhd_screen_point(s_head, s_spot)) {
        x = clampf(640.0f + s_spot[0] + 62.0f + 12.0f * s_hearts, 40.0f, 1240.0f);
        y = clampf(360.0f - s_spot[1], 40.0f, 680.0f);
    }
#endif
    f32 full = s_stamina / s_max; /* one wheel: more stamina makes it empty slower */
    static const u32 dim[4]    = {0x37872DFF, 0x1F6499FF, 0x99261FFF, 0x9C7F10FF};
    u32 color = s_tier_color[s_tier];
    if (s_tired) {
        color = s_blink < 0.15f ? 0xF2F2F2FF : 0x7C7C7CFF; /* out of stamina: flashing white */
    } else if (full < 0.3f && s_blink >= 0.15f) {
        color = dim[s_tier]; /* running low: it pulses */
    }
    f32 k = 1.0f + WHEEL_GROWTH * s_hearts;
    wheel_arc(list, x, y, 20.0f * k, 11.0f * k, 1.0f, 0x1A2419FF); /* dark track */
    wheel_arc(list, x, y, 20.0f * k, 7.0f * k, full, color);
}

static void put_shape(u32 list, u32 kind, f32 x, f32 y, f32 w, f32 h, f32 size, u32 rgba) {
    s_line.kind = kind;
    s_line.anchor = WWHD_HUD_TOP_LEFT;
    s_line.x = x;
    s_line.y = y;
    s_line.w = w;
    s_line.h = h;
    s_line.size = size;
    s_line.thickness = 1.0f;
    s_line.u1 = 1.0f;
    s_line.v1 = 1.0f;
    s_line.rgba = rgba;
    wwhd_hud_emit(list, &s_line);
}

static wwhd_hud_element s_text;

/* One centred line of text, with a shadow */
static void put_text(u32 list, const char* text, f32 cx, f32 y, f32 size, u32 rgba) {
    u32 bytes = 0;
    while (text[bytes] != 0) {
        bytes++;
    }
    u32 font = wwhd_hud_game_font() ? WWHD_HUD_FONT_MESSAGE : WWHD_HUD_FONT_PORT;
    f32 width = font ? wwhd_hud_text_width(font, text, bytes, size) : 0.0f;
    if (width <= 0.0f) {
        width = (f32)bytes * size * 0.42f;
    }
    for (int i = 0; i < 2; i++) {
        s_text.kind = WWHD_HUD_TEXT;
        s_text.anchor = WWHD_HUD_TOP_LEFT;
        s_text.x = cx - width * 0.5f + (i ? 0.0f : 2.0f);
        s_text.y = y + (i ? 0.0f : 2.0f);
        s_text.w = width;
        s_text.h = size;
        s_text.size = size;
        s_text.thickness = 1.0f;
        s_text.u1 = 1.0f;
        s_text.v1 = 1.0f;
        s_text.rgba = i ? rgba : 0x000000C0;
        s_text.image = font;
        s_text.text = text;
        s_text.text_bytes = bytes;
        wwhd_hud_emit(list, &s_text);
    }
}

/* A red "!" over each enemy about to use an unblockable attack */
static void warning_hud(u32 list) {
    for (int i = 0; i < MAX_FOES; i++) {
        if (s_foes[i].actor == 0 || s_foes[i].show <= 0.0f) {
            continue;
        }
        fopAc_ac_c* actor = (fopAc_ac_c*)s_foes[i].actor;
        s_head[0] = actor->eyePos.x;
        s_head[1] = actor->eyePos.y + 70.0f;
        s_head[2] = actor->eyePos.z;
        if (!wwhd_screen_point(s_head, s_spot)) {
            continue;
        }
        f32 x = clampf(640.0f + s_spot[0], 30.0f, 1250.0f);
        f32 y = clampf(360.0f - s_spot[1], 60.0f, 690.0f);
        /* It pops in big, then settles */
        f32 k = 1.15f + clampf((s_foes[i].show - WARNING_SHOWS + 0.12f) * 6.0f, 0.0f, 0.7f);
        put_shape(list, WWHD_HUD_RECT, x - 8.0f * k, y - 50.0f * k, 16.0f * k, 37.0f * k, 1.0f, 0x200000FF);
        put_shape(list, WWHD_HUD_CIRCLE, x, y, 0.0f, 0.0f, 9.0f * k, 0x200000FF);
        put_shape(list, WWHD_HUD_RECT, x - 5.0f * k, y - 47.0f * k, 10.0f * k, 31.0f * k, 1.0f, 0xFF2A1EFF);
        put_shape(list, WWHD_HUD_CIRCLE, x, y, 0.0f, 0.0f, 6.0f * k, 0xFF2A1EFF);
    }
}

static char s_count[] = "You can't attack, dodge, block or parry: 10";
static char s_count_shield[] = "You can't block or parry: 15";

static int s_in_event = 0;
static int s_grew = 0;         /* 1 = a Piece of Heart, 2 = a Heart Container */
static int s_unlocked = 0;     /* and it brought a new tier */
static f32 s_grew_show = 0.0f; /* seconds left of the message */
static f32 s_grew_wait = 0.0f; /* lets the game's own music and message finish first */

/* See-through panel with a countdown, and a bar along the bottom that runs out with it */
static void notice(u32 list, const char* title, const char* why, char* count, int size, f32 seconds, f32 total) {
    int left = (int)clampf(seconds + 0.99f, 1.0f, 19.0f);
    int end = size - 1;
    count[end - 2] = left >= 10 ? '1' : ' ';
    count[end - 1] = (char)('0' + left % 10);
    put_shape(list, WWHD_HUD_RECT, 350.0f, 92.0f, 580.0f, 118.0f, 1.0f, 0x00000048);
    put_shape(list, WWHD_HUD_RECT, 350.0f, 92.0f, 580.0f, 2.0f, 1.0f, 0xFF6A5590);
    put_shape(list, WWHD_HUD_RECT, 350.0f, 206.0f,
              580.0f * clampf(seconds / total, 0.01f, 1.0f), 4.0f, 1.0f, 0xFF6A55D0);
    put_text(list, title, 640.0f, 100.0f, 34.0f, 0xFF6A55FF);
    put_text(list, why, 640.0f, 139.0f, 26.0f, 0xFFFFFFFF);
    put_text(list, count, 640.0f, 170.0f, 24.0f, 0xE8E0D0FF);
}

static f32 s_fee_show;
static char s_fee_text[48];
static void ambush_hud(u32 list);
static char s_boom_text[] = "Boomerang: 8";

static void stamina_hud(u32 list) {
    if (s_link == 0) {
        return;
    }
    if (wwhd_logic_step() - s_foes_ran > 45) {
        foes_step(10.0f); /* Link isn't being updated (a cutscene, say): never leave an enemy held */
    }
    if (s_link_step != 0 && wwhd_logic_step() - s_link_step > 25) {
        return; /* a menu is open: keep off it */
    }
    warning_hud(list);
    wheel_hud(list);
    if (s_boom_wait > 0.0f) {
        s_boom_text[sizeof(s_boom_text) - 2] = (char)('0' + (int)clampf(s_boom_wait + 0.99f, 0.0f, 9.0f));
        put_text(list, s_boom_text, 640.0f, 650.0f, 24.0f, 0xFFFFFFB0);
    }
    if (s_parry_show > 0.0f) {
        put_text(list, "Parried!", 640.0f, 210.0f, 34.0f, 0xBFFFB0FF);
    }
    if (s_in_event) {
        return;
    }
    ambush_hud(list);
    if (s_fee_show > 0.0f && s_numb <= 0.0f && !s_tired) {
        put_shape(list, WWHD_HUD_RECT, 350.0f, 92.0f, 580.0f, 56.0f, 1.0f, 0x00000048);
        put_shape(list, WWHD_HUD_RECT, 350.0f, 92.0f, 580.0f, 2.0f, 1.0f, 0xFF6A5590);
        put_text(list, s_fee_text, 640.0f, 106.0f, 28.0f, 0xFFB3A6FF);
    } else if (s_grew_show > 0.0f && s_grew_wait <= 0.0f && s_numb <= 0.0f && !s_tired) {
        const char* text = s_grew == 2 ? "Your stamina has increased significantly!" :
                           "Your stamina has increased slightly!";
        u32 color = s_tier_color[s_tier];
        put_shape(list, WWHD_HUD_RECT, 350.0f, 92.0f, 580.0f, s_unlocked ? 92.0f : 56.0f, 1.0f, 0x00000048);
        put_shape(list, WWHD_HUD_RECT, 350.0f, 92.0f, 580.0f, 2.0f, 1.0f, (color & 0xFFFFFF00) | 0x90);
        if (s_unlocked) {
            put_text(list, "You have unlocked a new level of stamina!", 640.0f, 104.0f, 29.0f, color);
            put_text(list, text, 640.0f, 145.0f, 24.0f, 0xFFFFFFFF);
        } else {
            put_text(list, text, 640.0f, 106.0f, 28.0f, 0x9CF58AFF);
        }
    }
    if (s_numb > 0.0f) {
        notice(list, "Your shield is disabled!", s_tired ? "Your hands hurt! No attacking or dodging yet." : "Your hands hurt!",
               s_count_shield, sizeof(s_count_shield), s_numb, NUMB_SECONDS);
    } else if (s_tired) {
        notice(list, "You are out of stamina!", "Your hands are numb.",
               s_count, sizeof(s_count), s_out, OUT_SECONDS);
    }
}

/* The wheel grows with Link's hearts. The save counts them in quarters: 12 at the start,
   +1 for a Piece of Heart, +4 for a boss's Heart Container, 80 at most. Hearts found
   before the mod was installed count too. */
static int s_seen_life = -1;

static f32 s_all_hearts = 0.0f; /* 0 = not read yet */
static int s_jingle = 0;        /* a new color was reached; plays once the item scene is over */
WWHD_GAME_FUNC(0x025E1918, void, game_jingle, (u32 music));

static int heart_tier(int life) {
    int hearts = life / 4; /* whole hearts only */
    return hearts >= 20 ? 3 : (hearts >= 15 ? 2 : (hearts >= 9 ? 1 : 0));
}

static void stamina_size(void) {
    if (s_all_hearts <= 0.0f) {
        s_all_hearts = clampf((f32)wwhd_config_float("stamina_all_hearts", STAMINA_ALL_HEARTS), 100.0f, 300.0f);
    }
    int life = dComIfGs_player_status_a.max_life;
    int extra = life < 12 ? 0 : (life > 80 ? 68 : life - 12);
    s_hearts = (f32)extra * (1.0f / 68.0f);
    s_max = STAMINA_FIRST + (s_all_hearts - STAMINA_FIRST) * s_hearts;
    s_tier = heart_tier(life);
    if (s_seen_life > 0 && life > s_seen_life) {
        int grew = life - s_seen_life >= 4 ? 2 : 1;
        s_grew = grew > s_grew ? grew : s_grew;
        s_grew_show = 5.0f;
        s_grew_wait = 1.0f;
        if (heart_tier(life) > heart_tier(s_seen_life)) {
            s_jingle = 1;
            s_unlocked = 1;
        }
        /* A fresh start: full wheel, no waiting, shield working */
        s_stamina = s_max;
        s_tired = 0;
        s_out = 0.0f;
        s_rest = 0.0f;
        s_numb = 0.0f;
    }
    s_seen_life = life;
    if (s_stamina > s_max) {
        s_stamina = s_max;
    }
}

/* Dying costs rupees. The game counts game overs in the save, so a fairy's rescue is free */
WWHD_GAME_INFO_MEMBER(0x5B48); /* rupees about to be added; the counter ticks to match */

static u16 deaths(void) {
    return *(u16*)(WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32) + WWHD_OFFSET_save_info + 0x15A);
}

static u16 s_deaths = 0;      /* before this one */
static int s_died = 0;
static f32 s_rescued = 0.0f;
static int s_fee_due = 0;
static f32 s_fee_wait = 0.0f;
static f32 s_fee_show = 0.0f; /* seconds left of the message */
static char s_fee_text[48];

/* Call every step with Link's hearts, and whether he was just loaded */
static void death_watch(int life, int loaded) {
    u16 count = deaths();
    if (loaded) {
        s_fee_due = s_died && count == (u16)(s_deaths + 1);
        s_fee_wait = 1.0f;
        s_died = 0;
    }
    if (life <= 0) {
        s_died = 1;
        s_rescued = 0.0f;
    } else if (s_died && count == s_deaths) {
        s_rescued += (f32)wwhd_logic_dt(); /* back on his feet with no game over */
        if (s_rescued > 3.0f) {
            s_died = 0;
        }
    }
    if (!s_died) {
        s_deaths = count;
    }
}

static void fee_text(int lost) {
    const char* text = lost > 0 ? "You lost ## rupees upon your death." : "You had no rupees to lose upon your death.";
    int n = 0;
    for (; *text != 0; text++) {
        if (*text != '#') {
            s_fee_text[n++] = *text;
        } else {
            if (lost >= 10) {
                s_fee_text[n++] = (char)('0' + lost / 10);
            }
            s_fee_text[n++] = (char)('0' + lost % 10);
            text++;
        }
    }
    s_fee_text[n] = 0;
}

static void death_fee(f32 dt, int event) {
    s_fee_show -= event ? 0.0f : dt;
    if (!s_fee_due || event) {
        return;
    }
    s_fee_wait -= dt;
    if (s_fee_wait > 0.0f) {
        return;
    }
    s_fee_due = 0;
    int have = dComIfGs_player_status_a.rupees;
    int lost = have < DEATH_RUPEES ? have : DEATH_RUPEES;
    *(s32*)(wwhd_play_get() + WWHD_GAME_INFO_OFFSET(0x5B48)) -= lost;
    fee_text(lost);
    s_fee_show = 5.0f;
}

/* The ambush clock. It runs from the moment a game is started or loaded, and waits
   just before the warning while an ambush wouldn't be fair */
static f32 s_ambush_clock = AMBUSH_EVERY;
static f32 s_ambush_load = 0.0f; /* seconds left to wait for them to load */
static int s_ambush_warn = 0;

static int s_ambush_music = 0;
static int s_ambush_laughed = 0;
WWHD_GAME_FUNC(0x025E1928, void, game_jingle_stop, (void));

static void ambush_over(void) {
    if (s_ambush_music) {
        s_ambush_music = 0;
        game_jingle_stop(); /* the area's own music carries on */
    }
    s_ambush_laughed = 0;
    s_ambush_left = 0.0f;
    s_ambush_load = 0.0f;
    s_ambush_clock = AMBUSH_EVERY;
}

static void ambush_step(f32 dt, s32 proc, int event, int loaded) {
    s_ambush_warn = 0;
    if (!AMBUSH_ON) {
        return;
    }
    const char* stage = (const char*)(wwhd_play_get() + WWHD_PLAY_START_STAGE_NAME_OFFSET);
    int title = stage[0] == 's' && stage[1] == 'e' && stage[2] == 'a' && stage[3] == '_' && stage[4] == 'T';
    if (loaded && (s_ambush_left > 0.0f || s_ambush_load > 0.0f)) {
        s_copies[0] = 0; /* the old area took them with it */
        s_copies[1] = 0;
        ambush_over();
    }
    if (title) {
        s_ambush_clock = AMBUSH_EVERY;
        return;
    }
    int water = at_sea() || (proc >= 0x35 && proc <= 0x37); /* sailing, swimming */
    s_copy_turn -= dt;
    /* Ganon's Tower ("GTower", "Ganon...") belongs to the real one: his maze has to stay readable */
    int tower = (stage[0] == 'G' && stage[1] == 'T') || (stage[0] == 'G' && stage[1] == 'a' && stage[2] == 'n');
    int fair = !water && !tower && s_boss_near <= 0.0f && has_sword() && dComIfGs_player_status_a.life > 0;

    if (s_ambush_load > 0.0f) {
        /* On their way */
        if (s_ambush_seen) {
            s_ambush_load = 0.0f;
            if (AMBUSH_MUSIC != 0) {
                game_jingle(AMBUSH_MUSIC);
                s_ambush_music = 1;
            }
            game_sound_start(AMBUSH_LAUGH);
        } else {
            s_ambush_load -= dt;
            if (s_ambush_load <= 0.0f) {
                ambush_over(); /* no room for them here: try again next time */
            }
        }
        return;
    }
    if (s_ambush_left > 0.0f) {
        if (event) {
            return;
        }
        s_ambush_left -= dt;
        if (s_ambush_left <= 0.0f || !fair || (s_copies[0] == 0 && s_copies[1] == 0)) {
            ambush_over();
        }
        return;
    }
    if (s_ambush_clock > AMBUSH_WARNING) {
        s_ambush_clock -= dt;
        return;
    }
    if (event || !fair) {
        return;
    }
    s_ambush_warn = 1;
    if (!s_ambush_laughed) {
        s_ambush_laughed = 1;
        game_sound_start(AMBUSH_LAUGH);
    }
    if (s_ambush_clock > 0.0f) {
        s_ambush_clock -= dt;
        return;
    }
    if (!on_foot(proc)) {
        return; /* climbing, falling, hanging: a moment more */
    }
    s_ambush_warn = 0;
    s_ambush_seen = 0;
    s_copy_hits[0] = 0;
    s_copy_hits[1] = 0;
    s_copy_placed[0] = 0;
    s_copy_placed[1] = 0;
    s_copy_swinging[0] = 0;
    s_copy_swinging[1] = 0;
    s_copy_turn = 0.0f;
    s_copy_reach[0] = AMBUSH_REACH;
    s_copy_reach[1] = AMBUSH_REACH;
    s_ambush_load = 5.0f;
    s_ambush_left = AMBUSH_SECONDS;
    s_copies[0] = spawn(s_link, 0xF1, 0xFFFF0013u, 0, 0.0f, 30.0f, 0); /* copy_place moves him */
    s_copies[1] = AMBUSH_COUNT > 1 ? spawn(s_link, 0xF1, 0xFFFF0043u, 0, 0.0f, 30.0f, 0) : 0;
    for (int i = 0; i < 2; i++) {
        if (s_copies[i] == 0xFFFFFFFFu) {
            s_copies[i] = 0;
        }
    }
}

static char s_ambush_text[] = "A phantom's shadow creeps toward you... 15";

static void ambush_hud(u32 list) {
    if (!s_ambush_warn) {
        return;
    }
    int left = (int)clampf(s_ambush_clock + 0.99f, 0.0f, 15.0f);
    int end = (int)sizeof(s_ambush_text) - 1;
    s_ambush_text[end - 2] = left >= 10 ? '1' : ' ';
    s_ambush_text[end - 1] = (char)('0' + left % 10);
    put_shape(list, WWHD_HUD_RECT, 350.0f, 570.0f, 580.0f, 54.0f, 1.0f, 0x00000048);
    put_shape(list, WWHD_HUD_RECT, 350.0f, 570.0f, 580.0f, 2.0f, 1.0f, 0xB56BFF90);
    put_text(list, s_ambush_text, 640.0f, 584.0f, 27.0f, s_blink < 0.15f ? 0xD9A8FFFF : 0x7A3FC8FF);
}

static void stamina_step(int loaded) {
    f32 dt = (f32)wwhd_logic_dt();
    if (!s_hud_ready) {
        s_hud_ready = 1;
        wwhd_hud_register(stamina_hud, WWHD_HUD_TV);
        wwhd_input_filter_register(stamina_input);
    }
    s32 proc = BK_FIELD(s_link, s32, 0x65F0);
    int event = *(wwhd_play_get() + WWHD_PLAY_EVENT_RUNNING_OFFSET) != 0;
    s_in_event = event;
    s_link_step = wwhd_logic_step();
    if (event) {
        foes_release();
    }
    death_fee(dt, event);
    stamina_size();
    if (event) {
        s_grew_wait = 1.0f;
    } else if (s_grew_wait > 0.0f) {
        s_grew_wait -= dt;
    }
    if (s_grew_wait <= 0.0f && s_jingle) {
        s_jingle = 0;
        if (MILESTONE_SOUND != 0) {
            game_jingle(MILESTONE_SOUND);
        }
    }
    if (s_grew_wait <= 0.0f && s_grew_show > 0.0f) {
        s_grew_show -= dt;
        s_wheel_show = 1.0f;
        if (s_grew_show <= 0.0f) {
            s_grew = 0;
            s_unlocked = 0;
        }
    }
    s_combat -= dt;
    s_boss_near -= dt; /* here, so it runs out in an empty room too */
    hookshot_watch();
    int fighting = s_combat > 0.0f && !event;
    f32 spend = 0.0f;
    if (fighting) {
        spend = price(s_move_cost);
        if (proc == 0x94 || proc == 0x95) {
            spend += price(DRAIN_BOW) * dt;
        }
    }
    s_move_cost = 0.0f;
    s_last_proc = proc;
    if (s_tired) {
        /* Worn out: the tier's delay, then the wheel fills in what is left of the 10 seconds */
        f32 fill = OUT_SECONDS - s_tier_delay[s_tier];
        s_out -= dt;
        s_wheel_show = 1.0f;
        s_stamina = s_out >= fill ? 0.0f : s_max * (1.0f - s_out / fill);
        if (s_out <= 0.0f) {
            s_out = 0.0f;
            s_rest = 0.0f;
            s_stamina = s_max;
            s_tired = 0;
        }
    } else if (spend > 0.0f) {
        spend_stamina(spend);
    } else if (fighting && s_stamina < s_max && proc >= 0x41 && proc <= 0x5C) {
        s_rest = s_tier_delay[s_tier]; /* no refill in the middle of an attack or while charging a spin */
        s_wheel_show = 1.0f;
    } else if (s_rest > 0.0f) {
        s_rest -= dt;
    } else if (s_stamina < s_max) {
        s_stamina += s_tier_refill[s_tier] * dt;
        s_wheel_show = 1.0f;
        if (s_stamina > s_max) {
            s_stamina = s_max;
        }
    } else {
        s_wheel_show -= dt; /* full: put the wheel away */
    }
    if (event) {
        s_wheel_show = 0.0f;
    }
    if (!event && s_numb > 0.0f) {
        s_numb -= dt;
    }
    s_parry_show -= dt;
    s_guard_age += dt;
    s_dodge_age = link_dodging() ? 0.0f : s_dodge_age + dt;
    foes_step(dt);
    ambush_step(dt, proc, event, loaded);
    s_block_mask = (!event && (s_tired || s_numb > 0.0f)) ? tired_buttons() : 0;
    s_boom_wait -= dt;
    if (s_combat <= 0.0f || s_boss_near > 0.0f) {
        s_boom_wait = 0.0f; /* never in the way of a puzzle or a boss */
    }
    if (!event && s_boom_wait > 0.0f && (on_foot(proc) || item_aim(proc))) {
        s_block_mask |= item_buttons(1);
    }
    s_blink += dt;
    if (s_blink > 0.3f) {
        s_blink = 0.0f;
    }
}

/* Damage to Link */

static s16 s_prev_life = -1;
static unsigned long long s_last_step = 0;

WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__execute, daPy_lk_c_execute_post, (void* self)) {
    s_link = (fopAc_ac_c*)self;
    f32 vx = s_link->current.pos.x - s_link_px;
    f32 vz = s_link->current.pos.z - s_link_pz;
    s_link_px = s_link->current.pos.x;
    s_link_pz = s_link->current.pos.z;
    int jumped = vx * vx + vz * vz > 200.0f * 200.0f; /* loading or warp */
    s_link_vx = jumped ? 0.0f : vx;
    s_link_vz = jumped ? 0.0f : vz;
    u32 save_ptr = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    if (save_ptr < 0x10000) {
        s_prev_life = -1;
        return;
    }

    /* Loading a save or an area starts over. A short gap doesn't: the game freezes
       for up to 8 frames when a sword hit lands, longest on finishers and knock-outs */
    int loaded = s_new_link;
    unsigned long long step = wwhd_logic_step();
    if (s_new_link || step - s_last_step > 60) {
        s_prev_life = -1;
    }
    if (s_new_link || step - s_last_step > 600) {
        s_new_link = 0;
        s_seen_life = -1;
        stamina_size();
        s_stamina = s_max;
        s_tired = 0;
        s_out = 0.0f;
        s_rest = 0.0f;
        s_combat = 0.0f;
        s_block_mask = 0;
        s_numb = 0.0f;
        s_hurt = 0;
        s_move_cost = 0.0f;
        s_boom_wait = 0.0f;
    }
    s_last_step = step;
    stamina_step(loaded);

    s16 cur_life = (s16)dComIfGs_player_status_a.life;

    if (s_prev_life > 0 && cur_life > 0 && cur_life < s_prev_life) {
        s16 loss = s_prev_life - cur_life;
        /* Hero Mode already doubled the loss: +half = 3x total.
           Normal mode: +the same again = 2x total. */
        s16 extra = hero_mode() ? ((loss + 1) / 2) : loss;
        if (s_copy_struck != 0 && step - s_copy_struck <= 8) {
            extra = (s16)(ambush_cost() - loss);
            extra = extra < 0 ? 0 : extra;
            s_copy_struck = 0;
        }
        s16 new_life = cur_life - extra;
        if (new_life < 0) {
            new_life = 0;
        }
        dComIfGs_player_status_a.life = (u16)new_life;
        cur_life = new_life;
    }

    if (s_hurt > 0) {
        /* What a block let through (already at full strength) */
        cur_life = (s16)(cur_life > s_hurt ? cur_life - s_hurt : 0);
        dComIfGs_player_status_a.life = (u16)cur_life;
        s_hurt = 0;
    }

    s_prev_life = cur_life;
    death_watch(cur_life, loaded);
}

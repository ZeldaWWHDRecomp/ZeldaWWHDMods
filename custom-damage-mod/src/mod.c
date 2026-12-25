#include "wwhd_guest.h"
#include "wwhd/actor.h"
#include "wwhd/animation.h"
#include "wwhd/functions.h"
#include "wwhd/save.h"

/* updated code assisted with Claude, shout out to Claude for finding the bugs! */
#define HERO_MODE 1

#define ANIM_MULTIPLIER 2.0f
#define MOVE_MULTIPLIER 1.5f /* set to 1.0f to turn off */
#define MAX_STEP_MOVE 600.0f /* bigger moves are treated as teleports */
#define NEAR_LINK_RANGE 400.0f /* no movement boost this close to Link */
#define ACTOR_GROUP_ENEMY 2
#define MAX_TRACKED_ACTORS 128
#define MAX_EXEC_DEPTH 8

/* Per-enemy execution stack (handles nesting + prevents animation speed leaks) */

static struct {
    fopAc_ac_c* actor;
    f32 start_x;
    f32 start_z;
} s_exec_stack[MAX_EXEC_DEPTH];
static int s_exec_depth = 0;

/* Animation speed */

static f32 s_saved_rate = 1.0f;
static f32 s_scaled_rate = 1.0f;
static int s_rate_modified = 0;

/* frame_update (027F2FC4) advances an animation each step */
WWHD_HOOK(WWHD_ADDR_frame_update, anim_pre, (J3DFrameCtrl* self)) {
    s_rate_modified = 0;
    if (s_exec_depth > 0 && self != 0) {
        s_saved_rate = self->mRate;
        s_scaled_rate = s_saved_rate * ANIM_MULTIPLIER;
        self->mRate = s_scaled_rate;
        s_rate_modified = 1;
    }
}

WWHD_HOOK_RETURN(WWHD_ADDR_frame_update, anim_post, (J3DFrameCtrl* self)) {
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

/* Enemy health */

static struct {
    fopAc_ac_c* actor;
    s8 boosted_max;
} s_tracked[MAX_TRACKED_ACTORS];
static int s_next_slot = 0;

static void boost_health(fopAc_ac_c* actor) {
    if (actor->max_health <= 0 || actor->health != actor->max_health) {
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
    actor->health = (s8)boosted;

    s_tracked[slot].actor = actor;
    s_tracked[slot].boosted_max = (s8)boosted;
}

WWHD_HOOK(WWHD_ADDR_fopAc_Delete, fopAc_Delete_pre, (fopAc_ac_c* actor)) {
    if (actor == 0) {
        return;
    }
    for (int i = 0; i < MAX_TRACKED_ACTORS; i++) {
        if (s_tracked[i].actor == actor) {
            s_tracked[i].actor = 0;
            s_tracked[i].boosted_max = 0;
            break;
        }
    }
}

/* Per-enemy step: health + animation + movement */

static fopAc_ac_c* s_link = 0; /* set by the Link hook below */

static int near_link(fopAc_ac_c* actor) {
    if (s_link == 0) {
        return 0;
    }
    f32 x = actor->current.pos.x - s_link->current.pos.x;
    f32 z = actor->current.pos.z - s_link->current.pos.z;
    return x * x + z * z <= NEAR_LINK_RANGE * NEAR_LINK_RANGE;
}

WWHD_HOOK(WWHD_ADDR_fopAc_Execute, fopAc_Execute_pre, (fopAc_ac_c* actor)) {
    if (actor != 0 && actor->group == ACTOR_GROUP_ENEMY) {
        boost_health(actor);
        if (s_exec_depth < MAX_EXEC_DEPTH) {
            s_exec_stack[s_exec_depth].actor = actor;
            s_exec_stack[s_exec_depth].start_x = actor->current.pos.x;
            s_exec_stack[s_exec_depth].start_z = actor->current.pos.z;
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
        f32 dx = actor->current.pos.x - s_exec_stack[s_exec_depth].start_x;
        f32 dz = actor->current.pos.z - s_exec_stack[s_exec_depth].start_z;
        if (!near_link(actor) &&
            dx * dx + dz * dz <= MAX_STEP_MOVE * MAX_STEP_MOVE) {
            actor->current.pos.x += dx * (MOVE_MULTIPLIER - 1.0f);
            actor->current.pos.z += dz * (MOVE_MULTIPLIER - 1.0f);
        }
    }
}

/* Damage to Link */

static s16 s_prev_life = -1;
static unsigned long long s_last_step = 0;

WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__execute, daPy_lk_c_execute_post, (void* self)) {
    s_link = (fopAc_ac_c*)self;
    u32 save_ptr = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    if (save_ptr < 0x10000) {
        s_prev_life = -1;
        return;
    }

    /* If Link skipped a logic step (loading, scene change), start over */
    unsigned long long step = wwhd_logic_step();
    if (step - s_last_step > 1) {
        s_prev_life = -1;
    }
    s_last_step = step;

    s16 cur_life = (s16)dComIfGs_player_status_a.life;

    if (s_prev_life > 0 && cur_life > 0 && cur_life < s_prev_life) {
        s16 loss = s_prev_life - cur_life;
        /* Hero Mode already doubled the loss: +half = 3x total.
           Normal mode: +the same again = 2x total. */
        s16 extra = HERO_MODE ? ((loss + 1) / 2) : loss;
        s16 new_life = cur_life - extra;
        if (new_life < 0) {
            new_life = 0;
        }
        dComIfGs_player_status_a.life = (u16)new_life;
        cur_life = new_life;
    }

    s_prev_life = cur_life;
}

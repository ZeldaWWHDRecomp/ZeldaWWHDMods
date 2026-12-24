#include "wwhd_guest.h"
#include "wwhd/actor.h"
#include "wwhd/animation.h"
#include "wwhd/functions.h"
#include "wwhd/save.h"

/* Configured for Hero Mode: 1.5x mod * 2x Hero Mode = 3x total damage */
#define IS_HERO_MODE           1
#define ENEMY_SPEED_MULTIPLIER 2.0f
#define ACTOR_GROUP_ENEMY      2
#define MAX_TRACKED_ACTORS     128

static s16 s_prev_life       = -1;
static int s_in_enemy_update = 0;
static f32 s_saved_rate      = 1.0f;
static int s_rate_modified   = 0;

static fopAc_ac_c* s_scaled_actors[MAX_TRACKED_ACTORS];
static int s_scaled_count = 0;

static int is_actor_scaled(fopAc_ac_c* actor) {
    for (int i = 0; i < s_scaled_count; i++) {
        if (s_scaled_actors[i] == actor) {
            return 1;
        }
    }
    return 0;
}

static void mark_actor_scaled(fopAc_ac_c* actor) {
    for (int i = 0; i < s_scaled_count; i++) {
        if (s_scaled_actors[i] == 0) {
            s_scaled_actors[i] = actor;
            return;
        }
    }
    if (s_scaled_count < MAX_TRACKED_ACTORS) {
        s_scaled_actors[s_scaled_count++] = actor;
    } else {
        static int s_ring_idx = 0;
        s_scaled_actors[s_ring_idx] = actor;
        s_ring_idx = (s_ring_idx + 1) % MAX_TRACKED_ACTORS;
    }
}

static void unmark_actor_scaled(fopAc_ac_c* actor) {
    for (int i = 0; i < s_scaled_count; i++) {
        if (s_scaled_actors[i] == actor) {
            s_scaled_actors[i] = 0;
            return;
        }
    }
}

/* 1. Speed up enemy & boss skeletal animations to 2.0x during their execute step */
WWHD_HOOK(WWHD_ADDR_J3DFrameCtrl_ct_l, J3DFrameCtrl_update_pre, (J3DFrameCtrl* self)) {
    if (s_in_enemy_update > 0 && self != 0) {
        s_saved_rate = self->mRate;
        self->mRate = s_saved_rate * ENEMY_SPEED_MULTIPLIER;
        s_rate_modified = 1;
    }
}

WWHD_HOOK_RETURN(WWHD_ADDR_J3DFrameCtrl_ct_l, J3DFrameCtrl_update_post, (J3DFrameCtrl* self)) {
    if (s_rate_modified && self != 0) {
        self->mRate = s_saved_rate;
        s_rate_modified = 0;
    }
}

/* 2. Double enemy & boss HP (0.5x damage dealt) ONCE per spawn + flag enemy tick */
WWHD_HOOK(WWHD_ADDR_fopAc_Execute, fopAc_Execute_pre, (fopAc_ac_c* actor)) {
    if (actor != 0 && actor->group == ACTOR_GROUP_ENEMY) {
        if (actor->health <= 0) {
            unmark_actor_scaled(actor);
        } else if (actor->max_health > 1 && actor->health == actor->max_health && !is_actor_scaled(actor)) {
            int doubled = (int)actor->max_health * 2;
            if (doubled > 127) {
                doubled = 127;
            }
            actor->max_health = (s8)doubled;
            actor->health = (s8)doubled;
            mark_actor_scaled(actor);
        }
        s_in_enemy_update++;
    }
}

WWHD_HOOK_RETURN(WWHD_ADDR_fopAc_Execute, fopAc_Execute_post, (fopAc_ac_c* actor)) {
    if (actor != 0 && actor->group == ACTOR_GROUP_ENEMY && s_in_enemy_update > 0) {
        s_in_enemy_update--;
    }
}

/* 3. Scale Link's incoming damage to 3x total (1.5x on top of Hero Mode's 2x) */
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_lk_c__execute, daPy_lk_c_execute_post, (void* self)) {
    (void)self;
    u32 save_ptr = WWHD_GAME_DATA(WWHD_ADDR_save_info_pointer, u32);
    if (save_ptr < 0x10000) {
        s_prev_life = -1;
        return;
    }

    s16 cur_life = (s16)dComIfGs_player_status_a.life;

    /* Reset tracking on title screen, file load, or death */
    if (s_prev_life <= 0 || cur_life <= 0) {
        s_prev_life = cur_life;
        return;
    }

    if (cur_life < s_prev_life) {
        s16 loss = s_prev_life - cur_life;
        s16 extra_loss = IS_HERO_MODE ? (loss / 2) : (loss * 2);

        s16 new_life = cur_life - extra_loss;
        if (new_life < 0) {
            new_life = 0;
        }

        dComIfGs_player_status_a.life = (u16)new_life;
        cur_life = new_life;
    }

    s_prev_life = cur_life;
}

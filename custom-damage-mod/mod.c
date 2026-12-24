#include "wwhd_guest.h"
#include "wwhd/actor.h"
#include "wwhd/animation.h"
#include "wwhd/functions.h"
#include "wwhd/save.h"

/* Configured for Hero Mode: 1.5x mod * 2x Hero Mode = 3x total damage */
#define IS_HERO_MODE           1
#define ENEMY_SPEED_MULTIPLIER 2.0f
#define ACTOR_GROUP_ENEMY      2

static s16 s_prev_life       = -1;
static int s_in_enemy_update = 0;
static f32 s_saved_rate      = 1.0f;
static int s_rate_modified   = 0;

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

/* 2. Double enemy & boss HP (0.5x damage dealt) + flag enemy tick for 2.0x animation speed */
WWHD_HOOK(WWHD_ADDR_fopAc_Execute, fopAc_Execute_pre, (fopAc_ac_c* actor)) {
    if (actor != 0 && actor->group == ACTOR_GROUP_ENEMY) {
        /* Doubles initial HP on spawn AND catches mid-fight boss phase HP resets */
        if (actor->max_health > 0 && actor->health == actor->max_health && actor->max_health <= 63) {
            s8 doubled = (s8)(actor->max_health * 2);
            actor->max_health = doubled;
            actor->health = doubled;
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

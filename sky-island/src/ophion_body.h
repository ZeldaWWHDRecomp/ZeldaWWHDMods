/* SPDX-License-Identifier: MPL-2.0
 * ophion_body.h: the body that follows the head (wwhd_actor_pose). A small module of its own; the fight calls it.
 *
 * What it does. While he swims, the mod's code places the 22 spine bones: the body lies on the way the head has come, at any
 * speed, in any curve, up and down; a wave runs through it to the tail and it rolls slowly. The head, jaw, lids and crest keep
 * playing their clip. Around the clips that need the whole body (breach, lunge, hang, frozen, tail wave, ...) the code fades in
 * and out; when it takes over, it starts from the place every bone really has, so nothing jumps. A blow runs down the body as a
 * whip, with code and with clips. The rings round the neck and the side fins lag behind the turns.
 *
 * How to use it, with the actor's handle h:
 *   create():   ophion_body_start(&b, h, reason == WWHD_ACTOR_RESTORED);   nothing the struct held before counts
 *   execute():  ... move the actor (set_position, set_rotation), start clips ...
 *               ophion_body_step(&b, h, pos, yaw, follow);   once per step, LAST, with the place just given to the actor
 *   follow 1: the code has the body (clips swim, swim_tired). 0: the clip has it.
 *   Go on calling it with follow 0 while he is frozen or in any other clip (at least ten steps: it fades out in them), or call
 *   ophion_body_gone() once; a pose stays on the bones until it is taken off, also in a freeze. After a pause in the calls the
 *   next step with follow 1 starts from the bones again.
 *   when he is struck:  ophion_body_hit(&b, side, strength); side -1..1 (+: to his left), strength 0.4 (light) .. 1.0 (hard)
 *   a point that rides on him (posed() of a wwhd_actor_behavior_v2, or the next execute): ophion_body_point(&b, h, OB_GEM, out)
 *   ophion_body_gone(&b, h): gives all bones back to the clip at once.
 * pos: game units; yaw: radians, ahead = (sin yaw, 0, cos yaw). OphionBody must be static memory of the mod (the port reads the
 * poses there). After a full state is loaded the bones still have the saved pose: start() with `restored` 1 makes the next step
 * take the body over from them, whatever the struct held; the wave begins anew, softly. */
#pragma once
#include "wwhd_guest.h"
#include "wwhd/pose.h"
enum { OB_SPINE = 22, OB_TRACK = 160, OB_EXTRA = 8 };
enum { OB_GEM, OB_LAMP1, OB_LAMP2, OB_LAMP3, OB_MOUTH, OB_SKULL, OB_POINTS };
typedef struct {
    u32 magic, ready, follow, steps, last;
    u32 spine[OB_SPINE], extra[OB_EXTRA], pbone[OB_POINTS];
    wwhd_vec track[OB_TRACK];        /* where the neck was, one point every OB_STEP units; track[head] is the newest */
    u32 head, count;
    wwhd_vec at, off;                /* the neck now, in the world; how far it was from its place when the code took over */
    f32 yaw, speed, wave, hold;      /* hold: 0 the clip has the body .. 1 the code has it */
    f32 fresh, kept[OB_SPINE];       /* fresh: 1 just taken over .. 0; how each bone was turned about its length then, against the code's own idea */
    f32 turn, roll[2], lift;         /* the turning rate, eased; the roll's spring; */
    f32 lag[4], lagv[4], was[2];     /* rings and fins: sideways and up-down, place and speed; the neck's heading and pitch a step ago */
    f32 hit_t, hit_side, hit_k;      /* the whip: seconds since the blow (below 0: none) */
    wwhd_bone_pose pose[OB_SPINE + OB_EXTRA];
    f32 m[12];
} OphionBody;
void ophion_body_start(OphionBody* b, wwhd_actor_handle h, u32 restored);
void ophion_body_step(OphionBody* b, wwhd_actor_handle h, wwhd_vec pos, f32 yaw, u32 follow);
void ophion_body_hit(OphionBody* b, f32 side, f32 strength);
u32 ophion_body_point(OphionBody* b, wwhd_actor_handle h, u32 which, f32 out[3]);
void ophion_body_gone(OphionBody* b, wwhd_actor_handle h);

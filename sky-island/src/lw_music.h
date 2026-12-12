/* SPDX-License-Identifier: MPL-2.0   The Snuffer's (Lampwarden's) music: rime_music.h with his own tracks (the calls are explained there). */
#pragma once
#include "lw_music_tracks.h"
#include "rime_codec.h"
static const rc_src om_rc_src = {"assets/lw_music.rmc", 2052, rc_cum, rc_step_cum, 0};       /* after the header (1716) and 7 track entries */
#define OM_SRC om_rc_src
#define OM_LEVEL 0.53f      /* his music is less dense than Ophion's: 2 dB more brings it to the level of the game's own boss tracks */
#define OM_TAG om_watch_lw
#include "rime_music_lw.h"

/* om_away(1): he has vanished, the round goes on at 40 % until om_away(0); call it on every change, or on every step. Before the round's first beat (during the
 * entrance) it sets the level the round begins with. A stunned variation is not touched, and a new round begins at full level. */
#define OM_AWAY_GAIN 0.4f
static void om_away(u32 on) {
    om_voice* m = &om_v[om_main]; f32 g = on ? OM_AWAY_GAIN : 1.0f;
    if (!om_has_main || !m->active || m->fading || om_stunned || om_duck || (!om_in_round() && om_cue != OM_ENTRANCE) || m->to == g) return;
    if (m->wait || m->block < 5) { m->gain = m->to = g; m->ramp = 0; }
    else om_to(m, g, on ? OM_MS(250) : OM_MS(120), 0);
}

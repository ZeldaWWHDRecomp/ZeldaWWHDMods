/* SPDX-License-Identifier: MPL-2.0   Ophion's music: rime_music.h with his own tracks (the calls are explained there). */
#pragma once
#include "ophion_music_tracks.h"
#include "rime_codec.h"
static const rc_src om_rc_src = {"assets/ophion_music.rmc", 2292, rc_cum, rc_step_cum, 0};   /* the coded data after the header (1716) and 12 track entries */
#define OM_SRC om_rc_src
#define OM_TAG om_watch_ophion
#include "rime_music_oph.h"

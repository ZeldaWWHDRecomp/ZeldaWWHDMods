/* SPDX-License-Identifier: MPL-2.0
 * sky_music.h: the sky island's music player (music helper). Tracks: sky_music_tracks.h / assets/sky_music.rmc, format rime_codec.h, 32 kHz stereo.
 * Include it in ONE .c file of the island's code mod, after wwhd_guest.h, the music streamed from assets/sky_music.rmc (rime_codec.c).
 *
 *   sky_music_init()            once: registers sky_music_scene() for the scenes' `music` steps
 *   sky_music_scene(cue, phase, fade, reason)   the scene hook. START plays the cue; a cue that has a hold loop goes over into it by itself and
 *                               holds under message boxes until the next START. STOP fades that cue over `fade` game frames. RESTORE (end of a
 *                               scene): Finished lets the cue's piece end by itself and fades its loop over 1.5 s; Interrupted keeps a "bridge" cue
 *                               (flight_up_1, the short flights: they ring on through the stage load); anything else fades the cue in 0.5 s.
 *   sky_music_area(n)           once per logic step on the island's stages: 0 nothing, 1 outside (isle), 2 the fortress. It plays when no cue
 *                               plays, fades in 2 s after the last cue, crossfades 2.5 s when n changes, and ends 2 s after the calls stop.
 *   cue "game-<hex id>"          (also game_ or game:) the game's own music from the player's game: 0xC00000xx a stream (cutscene music, prepared and played 0.5 s later),
 *                               0x800000xx a main track (bgmStart with the step's fade). Our cue voices make way and the area waits; STOP or the scene's
 *                               RESTORE ends it (bgmStop: 1.5 s when the scene finished, 0.5 s else), and 2 s later our area music comes back by itself.
 *   sky_music_play(name)        a cue by name from code (hum_far in the dungeon's rooms); sky_music_stop(frames48k)
 * The game's own music (the sea's, a room's music_like) is kept silent while a cue or the area music plays, and comes back 2 s after; `hum` and
 * `hum_far` play beside it. A stage load ends everything except a bridge cue. When Link dies, ours fades and the game's death music takes over. */
#pragma once
#include "sky_music_tracks.h"
#include "rime_codec.h"
#define SKY_VOICES 6
#define SKY_OUT 960
#define SKY_CHUNKS 2
#define SKY_AHEAD 3840
#ifndef SKY_LEVEL
#define SKY_LEVEL 0.42f      /* the same as the dungeon's boss music: -7.5 dB, as the game plays its own streams */
#endif
#define SKY_MS(ms) ((u32)(ms) * 48u)
static const rc_src sky_rc_src = {"assets/sky_music.rmc", 2772, rc_cum, rc_step_cum, 0};     /* after the header (1716) and 22 track entries */
typedef struct { s32 track, cue; u32 block, active, fading, ramp, area, bridge, follow_done; f32 gain, step, to; } sky_voice;
typedef struct { rc_dec dec; f32 buf[2][RC_N]; u32 pos; f32 l, r; } sky_src;
static sky_voice sky_v[SKY_VOICES];
static sky_src sky_s[SKY_VOICES];
static f32 sky_mix[(OM_BLOCK_FRAMES + 1) * 2], sky_acc[SKY_OUT * 2];
static s16 sky_out[SKY_OUT * 2 * SKY_CHUNKS];
static u32 sky_out_left, sky_out_pos, sky_logging = 1;
static s32 sky_stream = -1, sky_capacity;
static unsigned long long sky_epoch;
static u32 sky_area_want, sky_area_now, sky_area_seen, sky_cue_quiet = 1000, sky_quiet = 1000, sky_room_off;
static s32 sky_area_voice = -1;
static void sky_log(const char* m) { if (sky_logging) wwhd_log(m); }
static void sky_log2(const char* m, const char* n) { if (sky_logging) { wwhd_log(m); wwhd_log(n); } }

static void sky_decode(u32 k) {
    sky_src* q = &sky_s[k];
    sky_mix[0] = q->l; sky_mix[1] = q->r;
    for (u32 i = 0; i < OM_BLOCK_FRAMES;) {
        if (q->pos == RC_N) { rc_frame(&q->dec, q->buf[0], q->buf[1]); q->pos = 0; }
        for (; i < OM_BLOCK_FRAMES && q->pos < RC_N; ++i, ++q->pos) { sky_mix[2 * i + 2] = q->buf[0][q->pos] * 32767.0f; sky_mix[2 * i + 3] = q->buf[1][q->pos] * 32767.0f; }
    }
    q->l = sky_mix[2 * OM_BLOCK_FRAMES]; q->r = sky_mix[2 * OM_BLOCK_FRAMES + 1];
}
static void sky_to(sky_voice* v, f32 gain, u32 frames, u32 end) {
    if (!v->active) return;
    if (!frames) { v->gain = gain; v->ramp = 0; if (end) v->active = 0; return; }
    v->ramp = frames; v->to = gain; v->step = (gain - v->gain) / (f32)frames; v->fading = end;
}
static s32 sky_play(s32 track, s32 cue, f32 gain, u32 area) {
    u32 k = 0, best = 0;
    for (; k < SKY_VOICES; ++k) if (!sky_v[k].active) break;
    if (k == SKY_VOICES) { for (k = 1; k < SKY_VOICES; ++k) if (sky_v[k].gain < sky_v[best].gain) best = k; k = best; }
    sky_voice* v = &sky_v[k];
    rc_open(&sky_s[k].dec, &sky_rc_src, om_track_offset[track], om_track_frames[track], om_track_last[track], om_track_loop[track]);
    sky_s[k].pos = RC_N; sky_s[k].l = sky_s[k].r = 0;
    v->track = track; v->cue = cue; v->block = 0; v->active = 1; v->fading = 0; v->ramp = 0; v->gain = gain; v->step = 0; v->to = gain;
    v->area = area; v->bridge = sky_bridge[cue]; v->follow_done = 0;
    return (s32)k;
}
/* ---- the game's own music by id (cue "game:<hex id>"): played from the player's own game, nothing of it is in our files ---- */
static u32 sky_game_id, sky_game_on, sky_game_wait, sky_dead;      /* sky_dead: Link died; no area music until the next stage */
static void sky_room(u32 on);
static void sky_game_go(u32 id, u32 fade);
static void sky_game_end(u32 fade);
static s32 sky_hex(const char* n, u32* id) {
    u32 v = 0, i = 0, d = 0;
    if (!(n[0] == 'g' && n[1] == 'a' && n[2] == 'm' && n[3] == 'e' && (n[4] == ':' || n[4] == '-' || n[4] == '_'))) return 0;      /* game-c0000015: the port's textual ids allow only a-z 0-9 - _ . */
    n += 5; if (n[0] == '0' && (n[1] == 'x' || n[1] == 'X')) n += 2;
    for (; n[i]; ++i) { char c = n[i]; u32 h = c >= '0' && c <= '9' ? (u32)(c - '0') : c >= 'a' && c <= 'f' ? (u32)(c - 'a' + 10) : c >= 'A' && c <= 'F' ? (u32)(c - 'A' + 10) : 99; if (h > 15 || ++d > 8) return 0; v = v * 16 + h; }
    if (!d || !(v & 0x80000000u)) return 0;
    *id = v; return 1;
}
static s32 sky_find(const char* n) {
    for (s32 t = 0; t < SKY_TRACKS; ++t) { const char* a = sky_name[t]; u32 i = 0; while (a[i] && a[i] == n[i]) ++i; if (!a[i] && !n[i]) return t; }
    return -1;
}
static void sky_cue_out(s32 cue, u32 frames) {        /* cue < 0: all cues */
    for (u32 k = 0; k < SKY_VOICES; ++k) if (sky_v[k].active && !sky_v[k].area && (cue < 0 || sky_v[k].cue == cue)) sky_to(&sky_v[k], 0, frames ? frames : 1, 1);
}
static u32 sky_start(s32 t) {
    if (t < 0) return 0;
    if (sky_game_on) sky_game_end(9);
    for (u32 k = 0; k < SKY_VOICES; ++k) if (sky_v[k].active && !sky_v[k].area) sky_to(&sky_v[k], 0, sky_cut[t] ? SKY_MS(40) : sky_v[k].bridge ? SKY_MS(1200) : SKY_MS(300), 1);      /* sky_cut: a drop, the old music stops dead */
    sky_play(t, t, 1.0f, 0); sky_log2("sky-music: cue", sky_name[t]);
    return 1;
}
static void sky_music_play(const char* name) { sky_start(sky_find(name)); }
static void sky_music_stop(u32 frames) { sky_cue_out(-1, frames); sky_log("sky-music: stop"); }
static u32 sky_music_scene(const char* cue, u32 phase, u32 fade_frames, u32 reason) {
    u32 gid;
    if (sky_hex(cue, &gid)) {
        if (phase == WWHD_SCENE_MUSIC_START) { sky_cue_out(-1, SKY_MS(300)); sky_game_go(gid, fade_frames); return 1; }
        if (sky_game_on && sky_game_id == gid) sky_game_end(phase == WWHD_SCENE_MUSIC_STOP ? fade_frames : (reason == 0 ? 45u : 15u));
        return 1;
    }
    s32 t = sky_find(cue);
    if (t < 0) { sky_log2("sky-music: unknown cue", cue); return 0; }
    if (phase == WWHD_SCENE_MUSIC_START) return sky_start(t);
    if (phase == WWHD_SCENE_MUSIC_STOP) { sky_cue_out(t, fade_frames * 1600u); return 1; }
    if (reason == 4 && sky_bridge[t]) { sky_log2("sky-music: interrupted, rings on", cue); return 1; }
    for (u32 k = 0; k < SKY_VOICES; ++k) {
        sky_voice* v = &sky_v[k];
        if (!v->active || v->area || v->cue != t) continue;
        if (reason == 0 && !om_track_loop[v->track]) { v->follow_done = 1; continue; }       /* the piece ends by itself, without its hold loop */
        sky_to(v, 0, reason == 0 ? SKY_MS(1500) : SKY_MS(500), 1);
    }
    return 1;
}
static void sky_music_area(u32 n) { sky_area_want = n; sky_area_seen = 0; }

/* ---- the game's music beside ours (as in the dungeon's rime_music.h) ---- */
#ifdef SKY_HOST_TEST
static void sky_game_go(u32 id, u32 fade) { (void)fade; sky_game_id = id; sky_game_on = 1; sky_log("sky-music: the game's own track"); }
static void sky_game_end(u32 fade) { (void)fade; sky_game_on = 0; sky_log("sky-music: the game's own track ends"); }
static void sky_game_step(void) {}
static void sky_room(u32 on) { sky_room_off = !on; }
static void sky_new_stage(void) {}
static u32 sky_dies(u32 self) { (void)self; return 0; }
static f32 sky_talk_duck(u32 self) { (void)self; return 1.0f; }
#else
#ifndef WWHD_ADDR_zeldaGFrameWork
#define WWHD_ADDR_zeldaGFrameWork 0x02024478
#endif
WWHD_GAME_FUNC(0x025E1960, void, sky_g_allMute, (u32 fade));
WWHD_GAME_FUNC(0x0201D84C, void, sky_g_stopBattle, (u32 self));
WWHD_GAME_FUNC(0x0280B68C, void, sky_g_setVolume, (u32 sound, f32 volume, u32 fade, u32 index));
static u32 sky_g_self(void) { return WWHD_GAME_DATA(0x101FFC78, u32); }
#define SKY_F(s, off) (*(volatile f32*)((s) + (off)))
#define SKY_W(s, off) (*(volatile u32*)((s) + (off)))
static u32 sky_scene_frames;
WWHD_GAME_FUNC(0x0202204C, void, sky_g_bgmStart, (u32 self, u32 id, u32 fade, u32 keepSub));          /* JAIZelBasic::bgmStart: a main track (sequence or recording) */
WWHD_GAME_FUNC(0x02021F28, void, sky_g_bgmStop, (u32 self, u32 fade, s32 keepSub));                   /* JAIZelBasic::bgmStop: the main track and the stream */
WWHD_GAME_FUNC(0x025E1934, void, sky_g_streamPrepare, (u32 id));                                       /* mDoAud_bgmStreamPrepare */
WWHD_GAME_FUNC(0x025E1944, void, sky_g_streamPlay, (void));                                           /* mDoAud_bgmStreamPlay */
static void sky_game_go(u32 id, u32 fade) {        /* 0xC00000xx: a stream (cutscene music), else a main track 0x800000xx */
    u32 s = sky_g_self(); if (!s) return;
    if (sky_room_off) sky_room(1);                  /* our mute factor off first, or the game's track would be silent */
    if ((id & 0xC0000000u) == 0xC0000000u) { sky_g_streamPrepare(id); sky_game_wait = 15; }
    else { sky_g_bgmStart(s, id, fade, 0); sky_game_wait = 0; }
    sky_game_id = id; sky_game_on = 1; sky_log("sky-music: the game's own track"); wwhd_log_hex("sky-music: id", id);
}
static void sky_game_end(u32 fade) {
    u32 s = sky_g_self(); sky_game_on = 0; sky_game_wait = 0;
    if (s) sky_g_bgmStop(s, fade, 0);
    sky_log("sky-music: the game's own track ends");
}
static void sky_game_step(void) { if (sky_game_wait && --sky_game_wait == 0 && sky_game_on) sky_g_streamPlay(); }
static void sky_room(u32 on) {
    u32 s = sky_g_self(); if (!s) return;
    sky_room_off = !on;
    *(volatile u8*)(s + 0xDA) = !on;
    if (!on) { sky_g_stopBattle(s); sky_g_allMute(20); sky_log("sky-music: the game's music off"); return; }
    SKY_F(s, 0x90) = 1.0f;
    if (SKY_W(s, 0x78)) sky_g_setVolume(SKY_W(s, 0x78), SKY_F(s, 0x94) * SKY_F(s, 0x98) * SKY_F(s, 0x9C) * SKY_F(s, 0xA0) * SKY_F(s, 0xA4) * SKY_F(s, 0xA8) * SKY_F(s, 0xAC) * SKY_F(s, 0xBC), 30, 0);
    sky_log("sky-music: the game's music on again");
}
static void sky_new_stage(void) {      /* a new stage: everything ends but a bridge cue; the game has set its own music up anew */
    u32 s = sky_g_self(), n = s ? SKY_W(s, 0x38) : 0;
    if (n < sky_scene_frames) {
        for (u32 k = 0; k < SKY_VOICES; ++k) if (!sky_v[k].bridge || sky_v[k].area) sky_v[k].active = 0; else sky_log("sky-music: a bridge cue rings on over the stage load");
        sky_area_voice = -1; sky_area_now = 0; sky_area_want = 0; sky_room_off = 0; sky_game_on = 0; sky_game_wait = 0; sky_dead = 0;
    }
    sky_scene_frames = n;
    if (sky_room_off && SKY_F(s, 0x90) != 0.0f) sky_g_allMute(0);
}
static u32 sky_dies(u32 self) {      /* the moment the game starts its death music (mMainBgmNum becomes DIE_LINK). Only the change counts: on a stage without
                                         music the number stays DIE_LINK after a death (or a state loaded after one) until the game starts another track */
    static u32 was = 0x8000000Au;
    u32 now = SKY_W(self, 0x88), hit = now == 0x8000000Au && was != 0x8000000Au;
    was = now; return hit;
}
static f32 sky_talk_duck(u32 self) { f32 w = SKY_F(self, 0x94) * SKY_F(self, 0x98); return w >= 0.0f && w <= 1.0f ? w : 1.0f; }
#endif

static void sky_area_switch(void) {     /* another area: crossfade (called in every sound step, also while nothing of ours plays) */
    if (sky_dead) sky_area_want = 0;
    if (sky_area_want == sky_area_now) return;
    if (sky_area_voice >= 0) sky_to(&sky_v[sky_area_voice], 0, SKY_MS(2500), 1);
    sky_area_voice = -1; sky_area_now = sky_area_want;
    if (sky_area_now) { s32 t = sky_area_now == 2 ? SKY_T_FORTRESS : SKY_T_ISLE; sky_area_voice = sky_play(t, t, 0.0f, 1); sky_log2("sky-music: area", sky_name[t]); }
}
static void sky_conduct(void) {        /* once per block of 20 ms */
    u32 cue_on = 0, mute = 0;
    for (u32 k = 0; k < SKY_VOICES; ++k) {
        sky_voice* v = &sky_v[k];
        if (!v->active || v->area) continue;
        cue_on = 1; if (sky_mutes[v->cue]) mute = 1;
        if (!v->follow_done && !om_track_loop[v->track] && sky_next[v->track] >= 0 && v->block >= sky_next_at[v->track] && !v->fading) {
            v->follow_done = 1; s32 j = sky_play(sky_next[v->track], v->cue, 0.0f, 0); sky_to(&sky_v[j], 1.0f, SKY_MS(1000), 0); sky_log2("sky-music: hold loop", sky_name[sky_next[v->track]]);
        }
    }
    if (sky_game_on) cue_on = 1;
    if (cue_on) sky_cue_quiet = 0; else if (sky_cue_quiet < 1000) ++sky_cue_quiet;
    if (sky_area_voice >= 0) {
        sky_voice* a = &sky_v[sky_area_voice];
        if (!a->active) sky_area_voice = -1;
        else if (cue_on && a->to != 0.0f) sky_to(a, 0.0f, SKY_MS(800), 0);
        else if (!cue_on && sky_cue_quiet >= 50 && a->to != 1.0f) sky_to(a, 1.0f, SKY_MS(2000), 0);
        if (a->active && (a->gain > 0 || a->to > 0)) mute = 1;
    }
    if (sky_game_on) mute = 0;
    if (mute) sky_quiet = 0; else if (sky_quiet < 1000) ++sky_quiet;
}
static u32 sky_render(f32 vol, f32 vol1, f32 area_vol, s16* out) {
    u32 any = 0;
    for (u32 i = 0; i < SKY_OUT * 2; ++i) sky_acc[i] = 0;
    sky_conduct();
    for (u32 k = 0; k < SKY_VOICES; ++k) {
        sky_voice* v = &sky_v[k];
        if (!v->active) continue;
        any = 1;
        if (v->block >= om_track_blocks[v->track]) { if (!om_track_loop[v->track]) { v->active = 0; continue; } v->block = 0; }
        sky_decode(k);
        if (v->gain != 0 || v->ramp) {
            f32 g = v->gain, m = v->area ? area_vol : 1.0f; const f32* x = sky_mix; f32* a = sky_acc;
            for (u32 j = 0; j < OM_BLOCK_FRAMES / 2; ++j, x += 4, a += 6) {
                f32 h = g * m;
                a[0] += x[0] * h; a[1] += x[1] * h;
                a[2] += (x[0] + 2.0f * x[2]) * (1.0f / 3.0f) * h; a[3] += (x[1] + 2.0f * x[3]) * (1.0f / 3.0f) * h;
                a[4] += (2.0f * x[2] + x[4]) * (1.0f / 3.0f) * h; a[5] += (2.0f * x[3] + x[5]) * (1.0f / 3.0f) * h;
                if (v->ramp) { u32 n = v->ramp < 3 ? v->ramp : 3; g += v->step * (f32)n; v->ramp -= n; if (!v->ramp) { g = v->to; if (v->fading) { v->active = 0; break; } } }
            }
            v->gain = g;
        }
        ++v->block;
    }
    f32 dv = (vol1 - vol) * (1.0f / (f32)SKY_OUT);
    for (u32 i = 0; i < SKY_OUT * 2; ++i) {
        if (!(i & 1)) vol += dv;
        f32 s = sky_acc[i] * vol; s32 q = (s32)(s >= 0 ? s + 0.5f : s - 0.5f);
        out[i] = (s16)(q > 32767 ? 32767 : q < -32768 ? -32768 : q);
    }
    return any;
}
static u32 sky_busy(void) { u32 b = 0; for (u32 k = 0; k < SKY_VOICES; ++k) b |= sky_v[k].active; return b; }
static void sky_feed(f32 area_vol) {
    unsigned long long e = wwhd_audio_epoch();
    if (e != sky_epoch) { sky_epoch = e; sky_stream = -1; }
    if (!sky_busy() && !sky_out_left) { if (sky_stream > 0) { wwhd_audio_close((u32)sky_stream); sky_stream = -1; } return; }
    if (sky_stream < 0) { sky_stream = wwhd_audio_open(48000, 2); sky_capacity = 0; if (sky_stream < 0) return; }
    s32 avail = wwhd_audio_available((u32)sky_stream);
    if (avail == WWHD_AUDIO_INVALID) { sky_stream = -1; return; }
    if (avail <= 0) return;
    if (avail > sky_capacity) sky_capacity = avail;
    if (!sky_out_left) {
        s32 room = SKY_AHEAD - (sky_capacity - avail); u32 n = 0;
        while (n < SKY_CHUNKS && (s32)((n + 1) * SKY_OUT) <= room && (s32)((n + 1) * SKY_OUT) <= avail) { if (!sky_render(SKY_LEVEL, SKY_LEVEL, area_vol, sky_out + 2 * SKY_OUT * n)) break; ++n; }
        if (!n) return;
        sky_out_left = n * SKY_OUT; sky_out_pos = 0;
    }
    u32 count = sky_out_left < (u32)avail ? sky_out_left : (u32)avail;
    s32 got = wwhd_audio_submit((u32)sky_stream, sky_out + 2 * sky_out_pos, count, 2);
    if (got == WWHD_AUDIO_INVALID) { sky_stream = -1; return; }
    if (got <= 0) return;
    sky_out_left -= (u32)got; sky_out_pos += (u32)got;
}
static void sky_room_and_us(void) {
    if (sky_game_on) return;
    if (!sky_quiet && !sky_room_off) sky_room(0);
    else if (sky_quiet >= 100 && sky_room_off) sky_room(1);       /* 2 s after our last muting sound */
}
static void sky_logic_step(void) {      /* once per logic step (Link acts): the area calls stop when he leaves the island's stages */
    if (sky_area_seen < 1000 && ++sky_area_seen == 60) sky_area_want = 0;
}
#ifdef SKY_HOST_TEST
static void sky_sound_step(void) { sky_game_step(); sky_area_switch(); if (sky_game_on && !sky_busy()) sky_conduct(); sky_room_and_us(); sky_feed(1.0f); }
#else
static void sky_music_init(void) { u32 r = wwhd_scene_music_register(sky_music_scene); wwhd_log_int("sky-music: scene hook registered", (int)r); }
WWHD_HOOK(WWHD_ADDR_daPy_Execute, sky_music_watch, (void* link)) { (void)link; sky_logic_step(); }
WWHD_HOOK(WWHD_ADDR_zeldaGFrameWork, sky_music_sound, (u32 self)) {      /* the game's own sound step: also while a scene or the menu stands still */
    static f32 duck = 1.0f;
    sky_new_stage();
    u32 died = sky_dies(self);                         /* looked at in every sound step, so only a real change counts */
    if (died) sky_dead = 1;
    sky_area_switch(); sky_game_step();
    if (sky_game_on && !sky_busy()) sky_conduct();      /* keeps the area's quiet counter at 0 while only the game's track plays */
    if (!sky_busy() && !sky_room_off && !sky_out_left) { if (sky_stream > 0) sky_feed(1.0f); return; }
    if (died && sky_busy()) { for (u32 k = 0; k < SKY_VOICES; ++k) sky_to(&sky_v[k], 0, SKY_MS(400), 1); sky_area_voice = -1; sky_area_now = 0; sky_room_off = 0; sky_log("sky-music: Link dies, the game's music takes over"); }
    sky_room_and_us();
    duck += (sky_talk_duck(self) - duck) * 0.2f; sky_feed(duck);
}
#endif

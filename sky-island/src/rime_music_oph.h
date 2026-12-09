/* SPDX-License-Identifier: MPL-2.0
 * rime_music.h: the boss music player of the Rime Observatory, version 2 (used by ophion_music.h and lw_music.h, each with its own data).
 *
 * The tracks are 32 kHz stereo in the format of rime_codec.h, about 12 KB a second; a loop's last frame fits its first one without a seam.
 * The player mixes in blocks of 20 ms (640 samples, 960 at 48 kHz for wwhd_audio_*). Up to 5 voices.
 *
 *   om_bed()         the quiet bed before the fight (loop), fades in over 1.5 s
 *   om_entrance()    the entrance cue; round 1 begins by itself at its end
 *   om_start()       round 1 from its first beat, at once (entrance skipped or already seen). Nothing happens when round 1 already plays
 *   om_round(n)      round n from its first beat, at once, without the change cue (a retry in round 2 or 3)
 *   om_phase2(), om_phase3()   the round change cue at once, then the new round by itself
 *   om_stun(1)       on the next half beat the round gives way to its stunned variation; om_stun(0) brings the round back on the next
 *                    half beat, at the place it would have reached. A round change or om_victory() ends it too
 *   om_lantern()     (Ophion) the cue for "a lantern lights up and he shies away". Right after the round change it holds round 3 back until
 *                    the scene's end; later it plays over the round, which steps back for that time
 *   om_victory()     the death cue at once, then silence
 *   om_rest()        (Ophion) a quiet, friendly loop for the room afterwards; om_fanfare(): our own victory piece, then the same loop
 *   om_game_fanfare()   the game's own boss victory fanfare from the player's own game (25 s, ends by itself), instead of om_fanfare()
 *   om_stop(frames)  fade everything out over so many 48 kHz frames (0 = at once)
 *   om_step(vol)     once per logic step; vol 1.0 = as loud as the game's own boss music
 *   om_state()       OM_IDLE, OM_MAIN (round 1), OM_PHASE2, OM_PHASE3, OM_BED, OM_ENTRANCE, OM_VICTORY, OM_REST
 *
 * The game's own music: while anything of ours plays (or the game's fanfare after it), the player keeps the room's music (music_like) and the
 * game's battle music silent, and gives them back 2 s after ours has ended, over 1 s. Nobody has to call anything for that. If om_step() stops being called
 * while Link still acts (he left the room, the actor is gone), the player ends our music after 3 s and gives the game's back by itself. A stage load
 * (death, save and quit, a loaded state) sets the game's music up anew; the player then ends its own and forgets what it had silenced. It never touches the
 * "only the save screen's own music" switch. */
#pragma once
#include "rime_codec_oph.h"
#define OM_V2 1
enum { OM_IDLE = 0, OM_MAIN = 1, OM_PHASE2 = 2, OM_VICTORY = 3, OM_PHASE3 = 4, OM_BED = 5, OM_ENTRANCE = 6, OM_REST = 7 };
#define OM_VOICES 5
#define OM_OUT_FRAMES 960
#define OM_CHUNKS 2
#define OM_AHEAD 3840           /* at most this much sound waits in the host's queue (80 ms), so the cues stay with the picture */
#ifndef OM_LEVEL
#define OM_LEVEL 0.42f          /* measured in the game's mix: our rounds then lie at -26 to -27 dBFS, the game's own boss tracks at -24 to -28 */
#endif
#define OM_MS(ms) ((u32)(ms) * 48u)

typedef struct { s32 track; u32 block, loop, active, fading, ramp, wait; f32 gain, step, to; } om_voice;   /* wait: blocks before it begins */
/* 32 -> 48 kHz: a polyphase low-pass (3 phases x 20 taps, Kaiser beta 8, cutoff 15 kHz at 96 kHz; each phase sums to 1, so the
 * level is the straight line's). The straight line left a mirror of the music above 16 kHz (-37 dB at 18 kHz, -87 dB at 20 kHz
 * now) and dulled 10-14 kHz by 2-5 dB (now 0.1 dB at 12 kHz). Cost: 20 multiply-adds per output sample and channel. */
#define OM_UP_TAPS 20
#define OM_UP_HIST (OM_UP_TAPS - 1)
static const f32 om_up[3][OM_UP_TAPS] = {
    {-0.00004803f, 0.00048676f, -0.00197245f, 0.00559644f, -0.01277909f, 0.02506280f, -0.04404028f, 0.07217307f, -0.11771689f, 0.23587603f, 0.89929606f, -0.07512150f, 0.01198273f, 0.00661878f, -0.01098645f, 0.00957753f, -0.00636195f, 0.00335985f, -0.00135206f, 0.00034866f},
    {0.00005429f, -0.00009892f, -0.00030968f, 0.00224143f, -0.00765556f, 0.01964936f, -0.04312201f, 0.08784165f, -0.18605056f, 0.62744999f, 0.62744999f, -0.18605056f, 0.08784165f, -0.04312201f, 0.01964936f, -0.00765556f, 0.00224143f, -0.00030968f, -0.00009892f, 0.00005429f},
    {0.00034866f, -0.00135206f, 0.00335985f, -0.00636195f, 0.00957753f, -0.01098645f, 0.00661878f, 0.01198273f, -0.07512150f, 0.89929606f, 0.23587603f, -0.11771689f, 0.07217307f, -0.04404028f, 0.02506280f, -0.01277909f, 0.00559644f, -0.00197245f, 0.00048676f, -0.00004803f}
};
typedef struct { rc_dec dec; f32 buf[2][RC_N]; u32 pos; f32 hist[OM_UP_HIST * 2]; } om_source;   /* hist: the last frames before the block (L R) */
static om_voice om_v[OM_VOICES];
static om_source om_src[OM_VOICES];
static u32 om_cue = OM_IDLE, om_main, om_stunned, om_stun_voice, om_stun_want, om_has_main, om_wraps, om_logging;
static u32 om_duck;             /* blocks until the round comes back after a lantern cue */
static s32 om_stream = -1, om_capacity;
static unsigned long long om_epoch, om_frames_out;
static f32 om_mix[(OM_BLOCK_FRAMES + OM_UP_HIST) * 2], om_acc[OM_OUT_FRAMES * 2];
static s16 om_out[OM_OUT_FRAMES * 2 * OM_CHUNKS];
static u32 om_out_left, om_out_pos;

static void om_log(const char* m) { if (om_logging) wwhd_log(m); }
static void om_log_int(const char* m, int v) { if (om_logging) wwhd_log_int(m, v); }

/* the next block of a voice: left/right at 32 kHz in om_mix[2 * OM_UP_HIST..]; before it the voice's last OM_UP_HIST frames */
static void om_decode(u32 k) {
    om_source* q = &om_src[k];
    for (u32 i = 0; i < OM_UP_HIST * 2; ++i) om_mix[i] = q->hist[i];
    f32* x = om_mix + 2 * OM_UP_HIST;
    for (u32 i = 0; i < OM_BLOCK_FRAMES;) {
        if (q->pos == RC_N) { rc_frame(&q->dec, q->buf[0], q->buf[1]); q->pos = 0; }
        for (; i < OM_BLOCK_FRAMES && q->pos < RC_N; ++i, ++q->pos) { x[2 * i] = q->buf[0][q->pos] * 32767.0f; x[2 * i + 1] = q->buf[1][q->pos] * 32767.0f; }
    }
    for (u32 i = 0; i < OM_UP_HIST * 2; ++i) q->hist[i] = om_mix[2 * OM_BLOCK_FRAMES + i];
}

static void om_to(om_voice* v, f32 gain, u32 frames, u32 end) {     /* ramp to a gain; end: the voice stops there */
    if (!v->active) return;
    if (v->wait && end) { v->active = 0; return; }
    if (!frames) { v->gain = gain; v->ramp = 0; if (end) v->active = 0; return; }
    v->ramp = frames; v->to = gain; v->step = (gain - v->gain) / (f32)frames; v->fading = end;
}
static void om_new_stage(void);
static void om_all_out(u32 frames) { om_new_stage(); for (u32 k = 0; k < OM_VOICES; ++k) om_to(&om_v[k], 0, frames, 1); om_has_main = 0; om_stunned = 0; om_stun_want = 0; om_duck = 0; }
static u32 om_play(s32 track, u32 loop, u32 wait, f32 gain) {
    u32 k = 0, best = 0;
    for (; k < OM_VOICES; ++k) if (!om_v[k].active) break;
    if (k == OM_VOICES) { for (k = 1; k < OM_VOICES; ++k) if (om_v[k].gain < om_v[best].gain) best = k; k = best; }
    om_voice* v = &om_v[k];
    rc_open(&om_src[k].dec, OM_DATA + om_track_offset[track], om_track_frames[track], om_track_last[track], om_track_loop[track]);
    om_src[k].pos = RC_N; for (u32 i = 0; i < OM_UP_HIST * 2; ++i) om_src[k].hist[i] = 0;
    v->track = track; v->block = 0; v->loop = loop; v->active = 1; v->fading = 0; v->ramp = 0; v->wait = wait; v->gain = gain; v->step = 0; v->to = gain;
    return k;
}
static void om_loop_track(u32 cue, s32 track, u32 wait, u32 fade_in) {
    om_main = om_play(track, 1, wait, fade_in ? 0.0f : 1.0f); om_has_main = 1; om_cue = cue; om_wraps = 0;
    if (fade_in) om_to(&om_v[om_main], 1, fade_in, 0);
}
static s32 om_round_track(u32 n) { return n >= 3 && OM_T_ROUND3 >= 0 ? OM_T_ROUND3 : n == 2 ? OM_T_ROUND2 : OM_T_ROUND1; }
static s32 om_stun_track(void) { return om_cue == OM_PHASE3 && OM_T_STUN3 >= 0 ? OM_T_STUN3 : om_cue == OM_PHASE2 ? OM_T_STUN2 : OM_T_STUN1; }
static u32 om_half_beat(void) { return om_cue == OM_PHASE3 ? OM_HALF3 : om_cue == OM_PHASE2 ? OM_HALF2 : OM_HALF1; }
static u32 om_in_round(void) { return om_cue == OM_MAIN || om_cue == OM_PHASE2 || om_cue == OM_PHASE3; }
static u32 om_cue_of(u32 n) { return n >= 3 ? OM_PHASE3 : n == 2 ? OM_PHASE2 : OM_MAIN; }

static void om_bed(void) {
    if (OM_T_BED < 0 || om_cue == OM_BED) return;
    om_all_out(OM_MS(400)); om_loop_track(OM_BED, OM_T_BED, 0, OM_MS(1500)); om_log("rime-music: bed");
}
static void om_round(u32 n) {
    if (n == 1 && om_cue == OM_MAIN && om_has_main && om_v[om_main].active && !om_v[om_main].wait) return;
    om_all_out(OM_MS(120)); om_loop_track(om_cue_of(n), om_round_track(n), 0, 0); om_log_int("rime-music: round, at once", (int)n);
}
static void om_start(void) { om_round(1); }
static void om_entrance(void) {
    om_all_out(OM_MS(250)); om_play(OM_T_ENTRANCE, 0, 0, 1); om_loop_track(OM_ENTRANCE, OM_T_ROUND1, OM_ENTRANCE_BLOCKS, 0); om_log("rime-music: entrance");
}
static void om_change(u32 n, s32 cue, u32 blocks) {
    if (om_cue == om_cue_of(n)) return;
    om_all_out(OM_MS(60)); om_play(cue, 0, 0, 1); om_loop_track(om_cue_of(n), om_round_track(n), blocks, 0); om_log_int("rime-music: change to round", (int)n);
}
static void om_phase2(void) { om_change(2, OM_T_CHANGE2, OM_CHANGE2_BLOCKS); }
static void om_phase3(void) { if (OM_T_ROUND3 >= 0) om_change(3, OM_T_CHANGE3, OM_CHANGE3_BLOCKS); }
static void om_stun(u32 on) { if (!on || om_in_round()) om_stun_want = on != 0; }
static void om_lantern(void) {
    if (OM_T_LANTERN < 0) return;
    om_play(OM_T_LANTERN, 0, 0, 1);
    if (!om_has_main || !om_in_round()) return;
    om_voice* m = &om_v[om_main];
    if (m->wait || (m->block < 50 && om_wraps == 0)) { m->wait = OM_LANTERN_BLOCKS; m->block = 0; m->gain = 1; m->ramp = 0; rc_open(&om_src[om_main].dec, OM_DATA + om_track_offset[m->track], om_track_frames[m->track], om_track_last[m->track], 1); om_src[om_main].pos = RC_N; for (u32 i = 0; i < OM_UP_HIST * 2; ++i) om_src[om_main].hist[i] = 0; }     /* right after the round change */
    else { om_to(m, 0.12f, OM_MS(250), 0); if (om_stunned) om_to(&om_v[om_stun_voice], 0, OM_MS(250), 1); om_stunned = 0; om_stun_want = 0; om_duck = OM_LANTERN_BLOCKS - 20; }
    om_log("rime-music: lantern");
}
static void om_victory(void) { if (om_cue == OM_VICTORY) return; om_all_out(OM_MS(60)); om_main = om_play(OM_T_VICTORY, 0, 0, 1); om_cue = OM_VICTORY; om_log("rime-music: death cue"); }
static void om_rest(void) { if (OM_T_REST < 0 || om_cue == OM_REST) return; om_all_out(OM_MS(800)); om_loop_track(OM_REST, OM_T_REST, 0, OM_MS(2500)); om_log("rime-music: rest"); }
static void om_fanfare(void) { if (OM_T_FANFARE < 0) return; om_all_out(OM_MS(200)); om_play(OM_T_FANFARE, 0, 0, 1); om_loop_track(OM_REST, OM_T_REST, OM_FANFARE_BLOCKS, 0); om_log("rime-music: fanfare"); }
static void om_stop(u32 fade_frames) { om_all_out(fade_frames); om_cue = OM_IDLE; om_log("rime-music: stop"); }
static u32 om_state(void) { return om_cue; }

/* ---- the game's music beside ours ---- */
static u32 om_quiet, om_room_off, om_idle_steps, om_fan_wait, om_fan_on;
#ifdef OM_HOST_TEST
static void om_room(u32 on, u32 fade) { (void)fade; om_room_off = !on; }
static void om_room_keep(void) {}
static void om_new_stage(void) {}
static void om_fan_start(void) {}
static u32 om_fan_plays(void) { return 0; }
#else
#ifndef WWHD_ADDR_zeldaGFrameWork
#define WWHD_ADDR_zeldaGFrameWork 0x02024478      /* JAIZelBasic::zeldaGFrameWork(self): the game's sound step */
#endif
WWHD_GAME_FUNC(0x025E1960, void, om_g_allMute, (u32 fade));                    /* mDoAud_bgmAllMute: the main track's volume to 0 */
WWHD_GAME_FUNC(0x0201D84C, void, om_g_stopBattle, (u32 self));                 /* JAIZelBasic::stopBattleBgm */
WWHD_GAME_FUNC(0x0280B68C, void, om_g_setVolume, (u32 sound, f32 volume, u32 fade, u32 index));    /* JAISound::setVolume */
WWHD_GAME_FUNC(0x025E1934, void, om_g_streamPrepare, (u32 id));                /* mDoAud_bgmStreamPrepare */
WWHD_GAME_FUNC(0x025E1944, void, om_g_streamPlay, (void));                     /* mDoAud_bgmStreamPlay */
static u32 om_g_self(void) { return WWHD_GAME_DATA(0x101FFC78, u32); }         /* JAIZelBasic::zel_basic */
static u32 om_scene;
#define OM_G_F(s, off) (*(volatile f32*)((s) + (off)))
#define OM_G_W(s, off) (*(volatile u32*)((s) + (off)))
static void om_room(u32 on, u32 fade) {
    u32 s = om_g_self(); if (!s) return;
    om_room_off = !on;
    *(volatile u8*)(s + 0xDA) = !on;                                           /* mBattleBgmDisabled; the game clears it with every stage */
    if (!on) { om_g_stopBattle(s); om_g_allMute(fade); om_log("rime-music: the room's own music off"); return; }
    OM_G_F(s, 0x90) = 1.0f;                                                    /* mMainBgmMuteVolume, one of the nine factors of the main track's volume */
    if (OM_G_W(s, 0x78)) om_g_setVolume(OM_G_W(s, 0x78), OM_G_F(s, 0x94) * OM_G_F(s, 0x98) * OM_G_F(s, 0x9C) * OM_G_F(s, 0xA0) * OM_G_F(s, 0xA4) * OM_G_F(s, 0xA8) * OM_G_F(s, 0xAC) * OM_G_F(s, 0xBC), fade, 0);
    om_log("rime-music: the room's own music on again");
}
static void om_new_stage(void) {                                               /* after a stage load: our music is over, and the game has set its own up anew */
    u32 s = om_g_self(), n = s ? OM_G_W(s, 0x38) : 0;                          /* mSceneFrameCount begins at 0 with every stage */
    if (n < om_scene) {
        for (u32 k = 0; k < OM_VOICES; ++k) om_v[k].active = 0;
        om_has_main = om_stunned = om_stun_want = om_duck = 0; om_cue = OM_IDLE; om_out_left = 0; om_room_off = 0; om_fan_wait = om_fan_on = 0;
    }
    om_scene = n;
}
static void om_room_keep(void) {                                               /* once per step */
    u32 s = om_g_self(); if (!s) return;
    om_new_stage();
    if (om_fan_wait && --om_fan_wait == 0) { om_g_streamPlay(); om_fan_on = 30; }
    if (om_room_off && OM_G_F(s, 0x90) != 0.0f) om_g_allMute(0);               /* the end of an item's jingle turns the room's music on again: not now */
}
static void om_fan_start(void) { om_g_streamPrepare(0xC0000003u); om_fan_wait = 15; }       /* JA_STRM_BOSS_CLEAR; it needs a moment to load */
static u32 om_fan_plays(void) { u32 s = om_g_self(); if (om_fan_on > 1) om_fan_on--; return om_fan_wait || om_fan_on > 1 || (om_fan_on && s && OM_G_W(s, 0x80)); }
#endif
static void om_game_fanfare(void) { om_all_out(OM_MS(400)); om_cue = OM_IDLE; om_fan_start(); om_log("rime-music: the game's fanfare"); }

static void om_conduct(void) {      /* once per block (20 ms): the changes that wait for the beat */
    if (!om_has_main) return;
    om_voice* m = &om_v[om_main];
    if (om_cue == OM_ENTRANCE && !m->wait) { om_cue = OM_MAIN; om_log("rime-music: round 1 (after the entrance)"); }
    if (om_duck && --om_duck == 0) om_to(m, om_stunned ? 0.0f : 1.0f, OM_MS(400), 0);
    if (om_stun_want != om_stunned && om_in_round() && !m->wait && !om_duck && m->block % om_half_beat() == 0) {
        om_stunned = om_stun_want;
        if (om_stunned) { om_stun_voice = om_play(om_stun_track(), 1, 0, 1); om_to(m, 0, OM_MS(90), 0); }
        else { om_to(&om_v[om_stun_voice], 0, OM_MS(160), 1); om_to(m, 1, OM_MS(60), 0); }
        om_log_int("rime-music: stunned", (int)om_stunned);
    }
}
static u32 om_render(f32 vol, f32 vol1, s16* out) {       /* one block of every voice: 960 frames */
    u32 any = 0;
    for (u32 i = 0; i < OM_OUT_FRAMES * 2; ++i) om_acc[i] = 0;
    om_conduct();
    for (u32 k = 0; k < OM_VOICES; ++k) {
        om_voice* v = &om_v[k];
        if (!v->active) continue;
        any = 1;
        if (v->wait) { --v->wait; continue; }
        if (v->block >= om_track_blocks[v->track]) {
            if (!v->loop) { v->active = 0; if (om_cue == OM_VICTORY && k == om_main) { om_cue = OM_IDLE; om_log("rime-music: death cue ended"); } continue; }
            v->block = 0; if (om_has_main && k == om_main) om_log_int("rime-music: loop wrap", (int)++om_wraps);
        }
        om_decode(k);                               /* also while it is silent under its stunned variation: it keeps its place */
        if (v->gain != 0 || v->ramp) {
            f32 g = v->gain; f32* a = om_acc;        /* 2 samples at 32 kHz -> 3 at 48 kHz through om_up */
            for (u32 j = 0; j < OM_BLOCK_FRAMES / 2; ++j, a += 6) {
                for (u32 p = 0; p < 3; ++p) {          /* output 3j + p lies at input 2j + 2p/3: phase (2p) % 3 from input 2j + (2p) / 3 */
                    const f32* c = om_up[(2 * p) % 3]; const f32* x = om_mix + 2 * (OM_UP_HIST + 2 * j + (2 * p) / 3);
                    f32 l = 0, r = 0;
                    for (u32 t = 0; t < OM_UP_TAPS; ++t) { l += c[t] * x[-2 * (s32)t]; r += c[t] * x[-2 * (s32)t + 1]; }
                    a[2 * p] += l * g; a[2 * p + 1] += r * g;
                }
                if (v->ramp) { u32 n = v->ramp < 3 ? v->ramp : 3; g += v->step * (f32)n; v->ramp -= n; if (!v->ramp) { g = v->to; if (v->fading) { v->active = 0; break; } } }
            }
            v->gain = g;
        }
        ++v->block;
    }
    f32 dv = (vol1 - vol) * (1.0f / (f32)OM_OUT_FRAMES);
    for (u32 i = 0; i < OM_OUT_FRAMES * 2; ++i) {
        if (!(i & 1)) vol += dv;
        f32 s = om_acc[i] * vol; s32 q = (s32)(s >= 0 ? s + 0.5f : s - 0.5f);
        out[i] = (s16)(q > 32767 ? 32767 : q < -32768 ? -32768 : q);
    }
    return any;
}
/* At most two service calls per step: each takes the stream's lock, and the host skips a 3 ms frame when it finds the lock taken. */
static void om_feed(f32 vol0, f32 vol1) {
    unsigned long long e = wwhd_audio_epoch(); u32 busy = 0;
    if (e != om_epoch) { om_epoch = e; om_stream = -1; }        /* the host cleared its streams: open again, keep the place */
    for (u32 k = 0; k < OM_VOICES; ++k) busy |= om_v[k].active;
    if (!busy && !om_out_left) { if (om_stream > 0) { wwhd_audio_close((u32)om_stream); om_stream = -1; } return; }
    if (om_stream < 0) { om_stream = wwhd_audio_open(48000, 2); om_capacity = 0; om_log_int("rime-music: wwhd_audio_open ->", om_stream); if (om_stream < 0) return; }
    s32 avail = wwhd_audio_available((u32)om_stream);
    if (avail == WWHD_AUDIO_INVALID) { om_stream = -1; return; }
    if (avail <= 0) return;
    if (avail > om_capacity) om_capacity = avail;
    if (!om_out_left) {
        s32 room = OM_AHEAD - (om_capacity - avail); u32 n = 0;
        while (n < OM_CHUNKS && (s32)((n + 1) * OM_OUT_FRAMES) <= room && (s32)((n + 1) * OM_OUT_FRAMES) <= avail) { f32 half = (vol0 + vol1) * 0.5f; if (!om_render((n ? half : vol0) * OM_LEVEL, (n ? vol1 : half) * OM_LEVEL, om_out + 2 * OM_OUT_FRAMES * n)) break; ++n; }
        if (!n) return;
        om_out_left = n * OM_OUT_FRAMES; om_out_pos = 0;
    }
    u32 count = om_out_left < (u32)avail ? om_out_left : (u32)avail;
    s32 got = wwhd_audio_submit((u32)om_stream, om_out + 2 * om_out_pos, count, 2);
    if (got == WWHD_AUDIO_INVALID) { om_stream = -1; return; }
    if (got <= 0) return;
    om_out_left -= (u32)got; om_out_pos += (u32)got; om_frames_out += (u32)got;
}
static f32 om_last_vol = 1.0f;
static u32 om_busy(void) { u32 b = 0; for (u32 k = 0; k < OM_VOICES; ++k) b |= om_v[k].active; return b; }
static void om_room_and_us(void) {      /* who plays: ours, or the room's own music */
    u32 busy = om_busy();
    om_room_keep();
    busy |= om_fan_plays();
    if (busy) om_quiet = 0; else if (om_quiet < 60) ++om_quiet;
    if (busy && !om_room_off) om_room(0, 20);
    else if (om_quiet >= 60 && om_room_off) { om_fan_on = 0; om_room(1, 30); }      /* 2 s after our last sound, so nothing comes in between two cues */
}
#ifdef OM_HOST_TEST
static void om_step(f32 vol) { om_room_and_us(); om_feed(vol, vol); }
#else
/* The fight says once per step that it is there and how loud. The sound itself is made in the game's own sound step below, which also runs
 * while the scene stands still (the short stop of a hit, the pause menu), so the music never breaks off there. */
static void om_step(f32 vol) { om_last_vol = vol; om_idle_steps = 0; }
#ifndef OM_TAG
#define OM_TAG om_watch
#endif
#define OM_CAT2(a, b) a##b
#define OM_CAT(a, b) OM_CAT2(a, b)
WWHD_HOOK(WWHD_ADDR_daPy_Execute, OM_TAG, (void* link)) {       /* Link acts, but nobody calls om_step(): he left the room, or the boss is gone */
    (void)link;
    if (++om_idle_steps == 90 && om_busy()) om_stop(OM_MS(900));
}
WWHD_HOOK(WWHD_ADDR_zeldaGFrameWork, OM_CAT(OM_TAG, _sound), (u32 self)) {
    static f32 duck = 1.0f, at = 1.0f;
    om_new_stage();
    if (!om_busy() && !om_room_off && !om_out_left && !om_fan_wait && !om_fan_on) { if (om_stream > 0) om_feed(0, 0); return; }
    if (OM_G_W(self, 0x88) == 0x8000000Au && om_busy()) { om_all_out(OM_MS(400)); om_cue = OM_IDLE; om_room(1, 0); om_quiet = 60; om_log("rime-music: Link dies, the game's music takes over"); }
    om_room_and_us();
    f32 want = OM_G_F(self, 0x94) * OM_G_F(self, 0x98), to;     /* as loud as the game keeps its own music while someone talks or the menu is open */
    if (!(want >= 0.0f && want <= 1.0f)) want = 1.0f;
    duck += (want - duck) * 0.2f; to = om_last_vol * duck; om_feed(at, to); at = to;
}
#endif

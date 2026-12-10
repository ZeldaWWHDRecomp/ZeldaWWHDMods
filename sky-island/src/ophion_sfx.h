/* SPDX-License-Identifier: MPL-2.0
 * ophion_sfx.h: Ophion's own sounds (synthesized by make_sfx.py: nothing from the game; assets/ophion_sfx.rmc, one track per
 * sound in the order of ophion_sfx_table.h's enum, packed by pack_sfx.py with the tables of his music so that the music's decoder
 * (rime_codec.c) plays them too), mixed into a stream of their own (wwhd_audio_*, 48 kHz mono): up to four at once, quieter
 * with the distance to Link. Each track: 32 kHz, the same signal on both channels, one frame (1024 samples) of silence in front,
 * which the voice skips. Included by rime_ophion.c after ophion_music.h.
 * The file (0.19 MB) is not in the mod's memory: as the game loads a room's sound bank with the room (JASWaveArcLoader), it is read into
 * the mod's heap when Ophion's room runs (sfx_step) and freed 3 s after that stops (Link has left the room, or the room is gone). */
#include "ophion_sfx_table.h"
#if !defined(OPHION_NO_SFX) && !defined(OPHION_NO_MUSIC)
#define SFX_VOICES 4
#define SFX_CHUNK 1600u          /* one logic step of 48 kHz */
#define SFX_AHEAD 4800u
static struct { s32 id; u32 pos3, frame, frames; f32 vol, last; rc_dec dec; f32 x[2][RC_N]; } sfx_v[SFX_VOICES];
static s32 sfx_stream = -1; static u32 sfx_left, sfx_from, sfx_tail;
static s16 sfx_out[SFX_CHUNK]; static f32 sfx_mix[SFX_CHUNK];
static unsigned long long sfx_epoch;
static u8* sfx_rmc;                  /* the whole file while the room runs, else null */
static u32 sfx_idle;                 /* Link's steps since sfx_step() was last called */
static rc_src sfx_src = {"assets/ophion_sfx.rmc", 0, rc_cum, rc_step_cum, 0};   /* Ophion's tables (pack_sfx.py packs the sounds with them) */
static u32 sfx_le32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static void sfx_load(void) {
    u8 head[16]; u32 size; s32 got;
    if (sfx_rmc || wwhd_asset_read("assets/ophion_sfx.rmc", 0, head, 16) != 16) return;
    size = 1716u + 48u * ((u32)head[6] | ((u32)head[7] << 8)) + sfx_le32(head + 12);
    if (size > (1u << 20) || !(sfx_rmc = (u8*)wwhd_malloc(size))) { sfx_rmc = 0; wwhd_log("ophion: no room for its sounds"); return; }
    got = wwhd_asset_read("assets/ophion_sfx.rmc", 0, sfx_rmc, size);
    if (got != (s32)size) { wwhd_free(sfx_rmc); sfx_rmc = 0; wwhd_log("ophion: its sounds could not be read"); return; }
    sfx_src.mem = sfx_rmc; sfx_src.base = 1716u + 48u * ((u32)sfx_rmc[6] | ((u32)sfx_rmc[7] << 8));
    wwhd_log_int("ophion: its sounds loaded with the room, bytes", (int)size);
}
static void sfx_unload(void) {
    int i; if (!sfx_rmc) return;
    for (i = 0; i < SFX_VOICES; i++) sfx_v[i].id = -1;
    sfx_src.mem = 0; wwhd_free(sfx_rmc); sfx_rmc = 0; wwhd_log("ophion: its sounds freed with the room");
}
static u32 sfx_u32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static void sfx_play(int id, f32 vol) {
    int i, k = 0; u32 far_on = 0, tracks;
    const u8* e;
    if (!sfx_rmc) sfx_load();
    if (!sfx_rmc) return;
    tracks = (u32)sfx_rmc[6] | ((u32)sfx_rmc[7] << 8); e = sfx_rmc + 1716 + 48u * (u32)id;
    if (id < 0 || (u32)id >= tracks || tracks != SFX_N) return;
    for (i = 0; i < SFX_VOICES; i++) { if (sfx_v[i].id < 0) { k = i; break; } if (sfx_v[i].frame >= far_on) { far_on = sfx_v[i].frame; k = i; } }
    rc_open(&sfx_v[k].dec, &sfx_src, sfx_u32(e + 28), sfx_u32(e + 36), sfx_u32(e + 40), 0);
    rc_frame(&sfx_v[k].dec, sfx_v[k].x[0], sfx_v[k].x[1]);          /* frame 0: the silence in front */
    rc_frame(&sfx_v[k].dec, sfx_v[k].x[0], sfx_v[k].x[1]);
    sfx_v[k].id = id; sfx_v[k].frames = sfx_u32(e + 36); sfx_v[k].frame = 2; sfx_v[k].pos3 = 0; sfx_v[k].last = 0; sfx_v[k].vol = vol; sfx_tail = 12;
}
static void sfx_init(void) { int i; for (i = 0; i < SFX_VOICES; i++) sfx_v[i].id = -1; sfx_left = sfx_from = 0; }
static void sfx_step(void) {
    int i, guard; u32 n;
    sfx_idle = 0; if (!sfx_rmc) sfx_load();          /* the room runs: its sounds in */
    if (sfx_stream >= 0 && sfx_epoch != wwhd_audio_epoch()) { sfx_stream = -1; sfx_left = 0; }
    if (sfx_stream < 0) { if (!sfx_tail) return; sfx_stream = wwhd_audio_open(48000, 1); sfx_epoch = wwhd_audio_epoch(); if (sfx_stream < 0) return; }
    for (guard = 0; guard < 4; guard++) {
        s32 room = wwhd_audio_available((u32)sfx_stream);
        if (room < 0 || 8192u - (u32)room >= SFX_AHEAD) return;
        if (!sfx_left) {
            int live = 0; for (n = 0; n < SFX_CHUNK; n++) sfx_mix[n] = 0;
            for (i = 0; i < SFX_VOICES; i++) if (sfx_v[i].id >= 0) {
                live = 1;
                for (n = 0; n < SFX_CHUNK; n++) {          /* 32 kHz to 48 kHz: two thirds of a source sample per output sample, linear */
                    u32 s = sfx_v[i].pos3 / 3u; f32 f = (f32)(sfx_v[i].pos3 % 3u) * (1.0f / 3.0f), a, b;
                    if (s >= RC_N) {
                        if (sfx_v[i].frame >= sfx_v[i].frames) { sfx_v[i].id = -1; break; }
                        sfx_v[i].last = sfx_v[i].x[0][RC_N - 1];
                        rc_frame(&sfx_v[i].dec, sfx_v[i].x[0], sfx_v[i].x[1]); sfx_v[i].frame++; sfx_v[i].pos3 -= 3u * RC_N; s -= RC_N;
                    }
                    a = s ? sfx_v[i].x[0][s - 1] : sfx_v[i].last; b = sfx_v[i].x[0][s];
                    sfx_mix[n] += (a + (b - a) * f) * 32767.0f * sfx_v[i].vol; sfx_v[i].pos3 += 2u;
                }
            }
            if (!live) { if (!sfx_tail) return; sfx_tail--; }
            for (n = 0; n < SFX_CHUNK; n++) { f32 a = sfx_mix[n]; sfx_out[n] = (s16)(a > 32000.0f ? 32000.0f : a < -32000.0f ? -32000.0f : a); }
            sfx_left = SFX_CHUNK; sfx_from = 0;
        }
        { s32 took = wwhd_audio_submit((u32)sfx_stream, sfx_out + sfx_from, sfx_left, 1); if (took <= 0) return; sfx_left -= (u32)took; sfx_from += (u32)took; }
    }
}
WWHD_HOOK(WWHD_ADDR_daPy_Execute, sfx_room_watch, (void* link)) {   /* Link acts, but the room no longer calls sfx_step(): out with its sounds */
    (void)link;
    if (sfx_rmc && ++sfx_idle == 90) sfx_unload();
}
#else
static void sfx_play(int id, f32 vol) { (void)id; (void)vol; }
static void sfx_init(void) {}
static void sfx_step(void) {}
#endif

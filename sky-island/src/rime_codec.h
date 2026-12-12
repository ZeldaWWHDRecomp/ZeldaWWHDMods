/* SPDX-License-Identifier: MPL-2.0
 * rime_codec.h: the decoder of the music's format (rime_codec.c, one copy for the whole mod: the island's, the Lampwarden's and Ophion's
 * players and Ophion's sounds share its code and its work buffers; each file brings its own tables in its rc_src). */
#pragma once
#define RC_N 1024
#define RC_S 128
#define RC_NC 968
#define RC_NB 25
/* where a decoder's bytes come from: an .rmc file of the package, read in pieces (asset), or the whole file in memory (mem: the sound
 * effects, loaded with their room); base: the offset of the coded data in the file (after the header and the track list); cum, scum: the
 * file's own tables */
typedef struct { const char* asset; u32 base; const u16 (*cum)[15][17]; const u16 (*scum)[42]; const u8* mem; } rc_src;
/* the window: the next bytes of the track, refilled before a frame when fewer than RC_NEED are left (no frame of our music needs more than
 * 1.5 KB; measured over every frame of every track). win_at: the track offset of win[0] */
#define RC_WIN 4096
#define RC_NEED 2048
typedef struct { const rc_src* src; const u8 *p; u32 off, last, frames, frame, x, win_at, win_len; s32 sf[2][RC_NB]; u8 prev[2][RC_NC + 1]; f32 over[2][RC_N]; u8 win[RC_WIN]; } rc_dec;
void rc_frame(rc_dec* d, f32* left, f32* right);
void rc_open(rc_dec* d, const rc_src* src, u32 off, u32 frames, u32 last, u32 loop);
/* the port's read of this package's own files (v0.6.2): bytes read, 0 at the end, -1 on failure; at most 1 MiB a call */
s32 wwhd_asset_read(const char* path, u32 offset, void* buffer, u32 size);


/* SPDX-License-Identifier: MPL-2.0
 * rime_codec.c: the decoder of the music's format (encoder: music2/work/rmc.py). A small transform coder of our own:
 * 32 kHz stereo in frames of 1024 samples, MDCT with a long window or eight short ones at sharp attacks, 25 bands with their own step,
 * left/right or middle/side per frame, range-coded (rANS) with tables of the file (rc_src). A track is read from its start to its end;
 * a loop's frame 0 overlaps with its last frame. The bytes come in through a 4 KB window per decoder, refilled from the package's
 * .rmc file (wwhd_asset_read) before a frame needs them: nothing of the music lies in the mod's memory. */
#include "wwhd_guest.h"
#include "rime_codec.h"
static const u16 rc_edge[RC_NB + 1] = {0,8,16,24,32,40,48,56,64,80,96,112,128,152,176,208,240,280,328,384,448,528,624,736,848,968};
static f32 rc_tw[2][RC_N / 2][2], rc_ft[2][RC_N / 4][2], rc_win[2][RC_N], rc_pow[4];      /* [0] long, [1] short */
static u32 rc_ready;
static s32 rc_q[2][RC_NC]; static f32 rc_c[RC_N], rc_z[RC_N / 2][2], rc_w2[RC_N / 2][2], rc_t[2 * RC_N];

static f32 rc_sin(f32 a) {      /* a in 0 .. pi/2 */
    f32 q = a * a; return a * (1.0f + q * (-1.6666667163e-1f + q * (8.3333337680e-3f + q * (-1.9841270114e-4f + q * (2.7557314297e-6f - q * 2.5052108e-8f)))));
}
static f32 rc_sinp(f32 t) {     /* sine of t * pi/2 for any t >= 0 */
    u32 k = (u32)t; f32 f = t - (f32)k; f32 v = (k & 1) ? rc_sin((1.0f - f) * 1.5707963268f) : rc_sin(f * 1.5707963268f); return (k & 2) ? -v : v;
}
static void rc_init(void) {
    if (rc_ready) return;
    for (u32 m = 0; m < 2; ++m) {
        u32 n = m ? RC_S : RC_N;
        for (u32 i = 0; i < n; ++i) { f32 s = rc_sinp(((f32)i + 0.5f) / (f32)n); rc_win[m][i] = rc_sinp(s * s); }
        for (u32 i = 0; i < n / 2; ++i) { f32 t = (4.0f * (f32)i + 1.0f) / (2.0f * (f32)n); rc_tw[m][i][0] = rc_sinp(t + 1.0f); rc_tw[m][i][1] = rc_sinp(t); }
        for (u32 i = 0; i < n / 4; ++i) { f32 t = 4.0f * (f32)i / (f32)(n / 2); rc_ft[m][i][0] = rc_sinp(t + 1.0f); rc_ft[m][i][1] = rc_sinp(t); }
    }
    rc_pow[0] = 1.0f; rc_pow[1] = 1.189207115f; rc_pow[2] = 1.414213562f; rc_pow[3] = 1.681792831f; rc_ready = 1;
}
static f32 rc_step(s32 sf) {        /* 2 ^ (sf / 4) */
    s32 e = sf >> 2; f32 v = rc_pow[sf & 3]; while (e < 0) { v *= 0.5f; ++e; } while (e > 0) { v *= 2.0f; --e; } return v;
}
/* DCT-IV of n values at distance `gap` by a complex FFT of n/2; scaled by sqrt(2/n) */
static void rc_dct4(f32* v, u32 n, u32 gap, u32 m) {
    u32 h = n / 2; f32 (*a)[2] = rc_z, (*b)[2] = rc_w2;
    for (u32 i = 0; i < h; ++i) { f32 re = v[2 * i * gap], im = v[(n - 1 - 2 * i) * gap], c = rc_tw[m][i][0], s = rc_tw[m][i][1]; a[i][0] = re * c + im * s; a[i][1] = im * c - re * s; }
    for (u32 l = h / 2, st = 1; l; l >>= 1, st <<= 1) {     /* Stockham */
        for (u32 j = 0; j < l; ++j) {
            f32 c = rc_ft[m][j * st][0], s = rc_ft[m][j * st][1];
            for (u32 k = 0; k < st; ++k) {
                f32 ar = a[j * st + k][0], ai = a[j * st + k][1], br = a[(j + l) * st + k][0], bi = a[(j + l) * st + k][1], dr = ar - br, di = ai - bi;
                b[2 * j * st + k][0] = ar + br; b[2 * j * st + k][1] = ai + bi; b[(2 * j + 1) * st + k][0] = dr * c + di * s; b[(2 * j + 1) * st + k][1] = di * c - dr * s;
            }
        }
        f32 (*t)[2] = a; a = b; b = t;
    }
    f32 g = n == RC_N ? 0.04419417382f : 0.125f;
    for (u32 i = 0; i < h; ++i) { f32 c = rc_tw[m][i][0], s = rc_tw[m][i][1]; v[2 * i * gap] = (a[i][0] * c + a[i][1] * s) * g; v[(n - 1 - 2 * i) * gap] = -(a[i][1] * c - a[i][0] * s) * g; }
}
static u32 rc_sym(rc_dec* d, const u16* cum, u32 n) {       /* cum: n + 1 sums up to 4096 */
    u32 v = d->x & 4095, lo = 0, hi = n;
    if (v < cum[1]) hi = 1; else while (hi - lo > 1) { u32 mid = (lo + hi) >> 1; if (cum[mid] <= v) lo = mid; else hi = mid; }
    d->x = (u32)(cum[lo + 1] - cum[lo]) * (d->x >> 12) + v - cum[lo];
    while (d->x < (1u << 23)) d->x = (d->x << 8) | *d->p++;
    return lo;
}
static u32 rc_flat(rc_dec* d, u32 bits) {
    u32 v = d->x & 4095, f = 4096u >> bits, s = v / f; d->x = f * (d->x >> 12) + (v - s * f);
    while (d->x < (1u << 23)) d->x = (d->x << 8) | *d->p++;
    return s;
}
static const u8 rc_ctx[86] = {0,1,2,3,4,5,5,6,6,7,7,7,8,8,8,8,9,9,9,9,9,9,10,10,10,10,10,10,10,10,11,11,11,11,11,11,11,11,11,11,11,11,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,
    13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,14};
static void rc_chunk(rc_dec* d) { d->x = ((u32)d->p[0] << 24) | ((u32)d->p[1] << 16) | ((u32)d->p[2] << 8) | d->p[3]; d->p += 4; }

/* the bytes: from memory at once, or through the window (Nintendo's streams: a small buffer refilled from the file as it plays) */
static void rc_seek(rc_dec* d, u32 at) {      /* the next frame starts at byte `at` of the track */
    if (d->src->mem) { d->p = d->src->mem + d->src->base + d->off + at; return; }
    d->win_at = at; d->win_len = 0; d->p = d->win;
}
static void rc_fill(rc_dec* d) {
    u32 used, keep; s32 got;
    if (d->src->mem) return;
    used = (u32)(d->p - d->win); keep = d->win_len - used;
    if (keep >= RC_NEED) return;
    for (u32 i = 0; i < keep; ++i) d->win[i] = d->win[used + i];
    d->win_at += used;
    got = wwhd_asset_read(d->src->asset, d->src->base + d->off + d->win_at + keep, d->win + keep, RC_WIN - keep);
    d->win_len = keep + (got > 0 ? (u32)got : 0); d->p = d->win;
    for (u32 i = d->win_len; i < RC_WIN; ++i) d->win[i] = 0;      /* past the file's end (never read by a whole track) */
}
/* decodes the next frame; out: 1024 samples left, 1024 right (the overlap of this frame with the one before) */
void rc_frame(rc_dec* d, f32* left, f32* right) {
    rc_fill(d);
    u32 t = d->frame, indep = t == 0 || t == d->frames - 1;
    if (t == d->frames - 1 || (t & 7) == 0) rc_chunk(d);
    u32 sh = rc_flat(d, 1), lslope = rc_flat(d, 1), rslope = rc_flat(d, 1), ms = rc_flat(d, 1);
    for (u32 c = 0; c < 2; ++c) {
        s32 last = -30, *q = rc_q[c]; u8* p = d->prev[c]; u32 a1 = 0, a2 = 0, a3 = 0, old = 0;
        for (u32 b = 0; b < RC_NB; ++b) { s32 v = (s32)rc_sym(d, d->src->scum[indep], 41) - 20; if (indep) d->sf[c][b] = last + v; else d->sf[c][b] += v; last = d->sf[c][b]; }
        for (u32 k = 0; k < RC_NC; ++k) {
            u32 p1 = p[k], n = 3 * a1 + 2 * a2 + a3;
            if (!indep) n += 2 * p1 + (k ? old : p1) + (k + 1 < RC_NC ? p[k + 1] : 0);
            u32 a = rc_sym(d, d->src->cum[k < 64 ? 0 : k < 328 ? 1 : 2][rc_ctx[n < 85 ? n : 85]], 16);
            a3 = a2; a2 = a1; a1 = a; old = p1; p[k] = (u8)a;
            if (a == 15) { u32 nb = rc_flat(d, 4), r = 1; while (nb--) r = (r << 1) | rc_flat(d, 1); a = r + 14; }
            q[k] = a ? (rc_flat(d, 1) ? -(s32)a : (s32)a) : 0;
        }
    }
    for (u32 b = 0; b < RC_NB; ++b) {
        f32 g0 = rc_step(d->sf[0][b]), g1 = rc_step(d->sf[1][b]);
        for (u32 k = rc_edge[b]; k < rc_edge[b + 1]; ++k) {
            f32 x = (f32)rc_q[0][k] * g0, y = (f32)rc_q[1][k] * g1;
            if (ms) { f32 l = (x + y) * 0.70710678f; y = (x - y) * 0.70710678f; x = l; }
            rc_t[k] = x; rc_t[RC_N + k] = y;
        }
    }
    for (u32 c = 0; c < 2; ++c) {
        f32* out = c ? right : left; f32* ov = d->over[c];
        for (u32 k = 0; k < RC_NC; ++k) rc_c[k] = rc_t[c * RC_N + k];
        for (u32 k = RC_NC; k < RC_N; ++k) rc_c[k] = 0;
        if (!sh) {
            const u32 pad = (RC_N - RC_S) / 2, h = RC_N / 2; rc_dct4(rc_c, RC_N, 1, 0);
            for (u32 i = 0; i < RC_N; ++i) {
                f32 y = i < h ? rc_c[h + i] : -rc_c[RC_N + h - 1 - i];
                f32 w = !lslope ? rc_win[0][i] : i < pad ? 0.0f : i < pad + RC_S ? rc_win[1][i - pad] : 1.0f;
                out[i] = ov[i] + y * w;
            }
            for (u32 i = 0; i < RC_N; ++i) {
                f32 y = i < h ? -rc_c[h - 1 - i] : -rc_c[i - h]; u32 r = RC_N - 1 - i;
                f32 w = !rslope ? rc_win[0][r] : r < pad ? 0.0f : r < pad + RC_S ? rc_win[1][r - pad] : 1.0f;
                ov[i] = y * w;
            }
        } else {
            const u32 pad = (RC_N - RC_S) / 2, h = RC_S / 2; static f32 b[2 * RC_N];
            for (u32 i = 0; i < 2 * RC_N; ++i) b[i] = 0;
            for (u32 s = 0; s < 8; ++s) {
                f32* u = rc_c + s; rc_dct4(u, RC_S, 8, 1);
                for (u32 i = 0; i < RC_S; ++i) {
                    b[pad + s * RC_S + i] += (i < h ? u[(h + i) * 8] : -u[(RC_S + h - 1 - i) * 8]) * rc_win[1][i];
                    b[pad + (s + 1) * RC_S + i] += (i < h ? -u[(h - 1 - i) * 8] : -u[(i - h) * 8]) * rc_win[1][RC_S - 1 - i];
                }
            }
            for (u32 i = 0; i < RC_N; ++i) { out[i] = ov[i] + b[i]; ov[i] = b[RC_N + i]; }
        }
    }
    if (++d->frame == d->frames) { d->frame = 0; rc_seek(d, 0); }
}
/* start of a track: a loop first decodes its last frame, whose second half belongs under frame 0 */
void rc_open(rc_dec* d, const rc_src* src, u32 off, u32 frames, u32 last, u32 loop) {
    static f32 dump[2][RC_N]; rc_init();
    d->src = src; d->off = off; d->frames = frames; d->last = last;
    for (u32 c = 0; c < 2; ++c) for (u32 i = 0; i < RC_N; ++i) d->over[c][i] = 0;
    if (loop) { rc_seek(d, last); d->frame = frames - 1; rc_frame(d, dump[0], dump[1]); }
    rc_seek(d, 0); d->frame = 0;
}

/* SPDX-License-Identifier: MPL-2.0   ophion_fx.c: see ophion_fx.h */
#include "ophion_fx.h"
#include "wwhd/functions.h"
#include "wwhd/bindings.h"
#include "wwhd/data.h"
#define FX_MAGIC 0x4F465833u
#ifndef FX_X                       /* the arena: its middle, the water */
#define FX_X (-2311.0f)
#define FX_Z (-5320.0f)
#define FX_WATER 1360.0f
#endif
#define FX_LANE 88.0f              /* half the calm strip */
#define FX_RUN 18.0f               /* the wave's way in a step */
#define FX_LAG 8.0f                /* how much farther back the crest is for every 168 units to the side, squared */
#define FX_FALL 20                 /* steps a star falls */
#define FX_MARK 45                 /* steps its mark shows before it lands */
#define FX_GAP 12                  /* steps between the stars */
#define FX_STAR_R 70.0f            /* a star hurts as far from its middle (the mark's ring is drawn at 92: 70 and half of Link's width) */
#define FX_PUFF_V 34.0f            /* the breath's way in a step, for FX_PUFF_T steps */
#define FX_PUFF_T 15
#define FX_FROST_T 120             /* how long the frost stays */
enum { B_WAVE = 0, B_LINE = 16, B_PUFF = 0, B_FROST = 14, B_STAR = 0, B_MARK = 5, B_FILL = 10, B_SPARK = 15, B_HIT = 25, B_PIECE = 26 };
enum { M_WAVE = 1, M_LINE = 2, M_BREATH = 4, M_STARS = 8, M_SPARKS = 16, M_PIECES = 32, M_SWELL = 64, M_LACE = 128, M_GLINT = 256 };
enum { W_RING = 31, W_BULGE = 37, W_HOLE = 38, W_FOAM = 39, W_LAP = 47, W_CHEV = 53, W_BAND = 58 };
WWHD_GAME_FUNC(0x025A847C, u32, fx_particle, (u32 control, u32 group, u32 id, void* pos, void* angle, void* scale, u32 alpha, u32 callback, s32 setup, u32 prm, u32 env, u32 scale2d));
WWHD_GAME_INFO_MEMBER(0x5AB0);
static const wwhd_quat fx_q0 = {0, 0, 0, 1};
static inline f32 fx_clamp(f32 v, f32 a, f32 b) { return v < a ? a : v > b ? b : v; }
static inline f32 fx_ease(f32 t) { t = fx_clamp(t, 0, 1); return t * t * (3 - 2 * t); }
static f32 fx_rnd(u32 n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (f32)(n & 0xFFFF) / 65535.0f; }   /* 0..1, the same for the same n */
/* the game's own splash: white drops (0x23), rings (0x3D) */
static void fx_splash(u32 id, f32 x, f32 y, f32 z, f32 size, u32 frames) {
    static f32 p[3], s[3]; u32 play = (u32)wwhd_play_get(), c, e; int ring = id == 0x3D; if (!play) return;
    c = *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5AB0)); if (!c) return; p[0] = x; p[1] = y; p[2] = z; s[0] = s[1] = s[2] = size;
    e = fx_particle(c, ring ? 5 : 1, id, p, 0, s, 255, ring ? (u32)&WWHD_GAME_DATA(0x1047B2E4, u8) : 0, -1, 0, 0, 0); if (e && frames) *(volatile s32*)(e + 0x5C) = (s32)frames;
}
static u32 fx_floor(f32 x, f32 z, f32* y) { f32 dx = x - FX_X, dz = z - FX_Z, r = wwhd_sqrt(dx * dx + dz * dz); *y = r < 240.0f ? 1500.0f : r < 340.0f ? 1480.0f : r > 1200.0f ? 1500.0f : FX_WATER; return *y > FX_WATER + 1; }
static void put(OphFx* f, u32 i, f32 x, f32 y, f32 z, wwhd_quat q, f32 scale) {
    wwhd_bone_pose* p = &f->pose[i]; p->flags = WWHD_BONE_ROTATE | WWHD_BONE_MOVE | WWHD_BONE_SCALE | WWHD_BONE_REPLACE | WWHD_BONE_ACTOR_SPACE; p->weight = 1;
    p->rotation[0] = q.x; p->rotation[1] = q.y; p->rotation[2] = q.z; p->rotation[3] = q.w; p->translation[0] = x - FX_X; p->translation[1] = y - FX_WATER; p->translation[2] = z - FX_Z; p->scale = scale;
}
static void hide(OphFx* f, u32 i) { put(f, i, FX_X, FX_WATER - 900.0f, FX_Z, fx_q0, 0); }
static wwhd_quat turn(f32 a) { wwhd_vec up = {0, 1, 0}; return wwhd_quat_about(up, a); }
static void find(OphFx* f, wwhd_actor_handle h) {
    static char name[4]; int i; f->h = h; for (i = 0; i < FX_BONES; ++i) { int k = i < FX_OLD ? i : i - FX_OLD; name[0] = i < FX_OLD ? 'b' : 'w'; name[1] = (char)('0' + k / 10); name[2] = (char)('0' + k % 10); name[3] = 0; f->bone[i] = wwhd_actor_bone(h, i == B_HIT ? "hit" : name); f->pose[i].bone = f->bone[i]; }
    f->shown = 0xFFFFFFFFu; wwhd_actor_set_position(h, FX_X, FX_WATER, FX_Z); wwhd_actor_set_rotation(h, 0, 0, 0);
}
/* dKy_get_seacolor = the light row's fourth pair (BG1) and what is added to it: every splash, drop and pillar takes its colour there */
void ophfx_light(u32 on) {
    static const s32 want[6] = {255, 255, 255, 0, 25, 71}; s32 a[6]; u32 i, env = wwhd_dKy_getEnvlight(); if (!env) return;
    for (i = 0; i < 6; ++i) a[i] = on ? want[i] - (s32)*(volatile u8*)(env + (i < 3 ? 0xB74 + i : 0xB78 + i - 3)) : 0;
    wwhd_dKy_bg1_addcol_amb_set(a[0], a[1], a[2], 1.0f); wwhd_dKy_bg1_addcol_dif_set(a[3], a[4], a[5], 1.0f);
}
void ophfx_stop(OphFx* f) { int i; ophfx_light(0); f->lane = f->wave = f->stars = f->jet_t = 0; for (i = 0; i < 3; ++i) f->up_t[i] = 0; for (i = 0; i < FX_PUFFS; ++i) f->pt[i] = 0; for (i = 0; i < FX_FROST; ++i) f->ft[i] = 0; for (i = 0; i < FX_SPARKS; ++i) f->kt[i] = 0; for (i = 0; i < OPHFX_PIECES; ++i) f->dt[i] = 0;
    for (i = 0; i < FX_RINGS; ++i) f->ring[i].t = 0; for (i = 0; i < FX_FOAMS; ++i) f->foam[i].t = 0; for (i = 0; i < FX_LAPS; ++i) f->lap[i].t = 0; for (i = 0; i < FX_CHEVS; ++i) f->chev[i].t = 0; for (i = 0; i < FX_DROPS; ++i) f->drop[i].t = 0; f->boil_t = f->hole_t = f->wake_t = f->crown_t = 0; f->bh = 0; f->sea = 0; }
void ophfx_start(OphFx* f, wwhd_actor_handle h) { if (f->magic != FX_MAGIC) { f->magic = FX_MAGIC; f->t = 0; f->pn = f->fn = f->kn = f->rn = f->mn = f->ln = f->cn = f->dn = 0; f->tint = 0; ophfx_stop(f); } wwhd_actor_set_collision(h, 5, 5, 0); find(f, h); }
u32 ophfx_busy(const OphFx* f) { int i; u32 b = f->lane | f->wave | f->stars; for (i = 0; i < FX_PUFFS; ++i) b |= f->pt[i] != 0; return b != 0; }

/* ---- the wave */
void ophfx_lines(OphFx* f, const f32 blow[3], const f32 link[3]) {
    f32 dx = FX_X - blow[0], dz = FX_Z - blow[2], d = wwhd_sqrt(dx * dx + dz * dz), sl; if (d < 1) d = 1;
    f->ix = blow[0]; f->iz = blow[2]; f->ux = dx / d; f->uz = dz / d; sl = link ? (link[0] - FX_X) * f->uz - (link[2] - FX_Z) * f->ux : 0; f->s0 = sl + (sl > 0 ? -190.0f : 190.0f); f->lane = 1; f->lane_t = 0; f->wave = 0; f->w = 40.0f;
}
void ophfx_wave(OphFx* f) { if (!f->lane) return; f->wave = 1; f->w = 40.0f; }
static f32 front(const OphFx* f, f32 side) { f32 k = (side - FX_LANE) / 168.0f; if (k < 0) k = 0; return f->w - FX_LAG * k * k; }     /* how far the crest is, `side` beside the strip's middle */
static void wave_step(OphFx* f) {
    int i; f32 yaw_s = f->ux, yaw_c = f->uz; wwhd_vec ahead = {yaw_s, 0, yaw_c}, up = {0, 1, 0}; wwhd_quat q = wwhd_quat_look(ahead, up); ++f->lane_t;
    /* the strip: eight pieces of foam edge, they come one after the other and breathe; gone when the wave has passed them */
    for (i = 0; i < FX_LINES; ++i) {
        f32 along = -280.0f + 80.0f * (f32)i, x = FX_X + f->ux * along + f->uz * f->s0, z = FX_Z + f->uz * along - f->ux * f->s0, y, way = (x - f->ix) * f->ux + (z - f->iz) * f->uz;
        f32 in = fx_ease(((f32)f->lane_t - 1.5f * (f32)i) / 6.0f), wob = 1.0f + 0.035f * wwhd_sin((f32)f->lane_t * 0.5f + (f32)i);
        if (!fx_floor(x, z, &y) || in <= 0 || (f->wave && f->w > way + 140.0f)) { hide(f, B_LINE + i); continue; }
        (void)wob; put(f, B_LINE + i, x, y + 1.0f + 0.6f * wwhd_sin((f32)f->lane_t * 0.5f + (f32)i), z, q, in);
    }
    if (!f->wave) { for (i = 0; i < FX_WAVES; ++i) hide(f, B_WAVE + i); return; }
    f->w += FX_RUN;
    for (i = 0; i < FX_WAVES; ++i) {
        f32 sg = i & 1 ? 1.0f : -1.0f, sd = FX_LANE + 60.0f + 108.0f * (f32)(i / 2), w = front(f, sd), s = f->s0 + sg * sd, x = f->ix + f->ux * w + f->uz * s, z = f->iz + f->uz * w - f->ux * s, r, lift, size, y;
        r = wwhd_sqrt((x - FX_X) * (x - FX_X) + (z - FX_Z) * (z - FX_Z)); lift = fx_ease((440.0f - r) / 90.0f);
        size = f->w < 250.0f ? f->w / 250.0f : f->w > 1150.0f ? (1300.0f - f->w) / 150.0f : 1.0f;
        if (size <= 0.02f || w < 20.0f || r > 1120.0f) { hide(f, B_WAVE + i); continue; }
        size *= 1.0f + 0.05f * wwhd_sin((f32)f->t * 0.7f + (f32)i * 1.9f);
        { f32 bend = -sg * 2.0f * FX_LAG * (sd - FX_LANE) / (168.0f * 168.0f); wwhd_vec a = wwhd_unit((wwhd_vec){f->ux - f->uz * bend, 0, f->uz + f->ux * bend}); put(f, B_WAVE + i, x, FX_WATER + 136.0f * lift - 12.0f, z, wwhd_quat_look(a, up), size); }      /* each piece stands along the bow */
        if (((u32)(f->w / FX_RUN) + (u32)i * 3) % 21 == 0) {      /* (a third of what was set blind) */ fx_floor(x, z, &y); fx_splash(0x23, x + f->ux * 40.0f, y + 20.0f, z + f->uz * 40.0f, 0.6f, 2); }
    }
    if (f->w >= 1300.0f) { f->wave = f->lane = 0; }
}

/* ---- the stars */
static void no_breath(OphFx* f) { u32 i; f->jet_t = 0; for (i = 0; i < FX_PUFFS; ++i) f->pt[i] = 0; for (i = 0; i < FX_FROST; ++i) f->ft[i] = 0; }      /* stars and breath share bones */
void ophfx_star_up(OphFx* f, u32 lamp, const f32 from[3]) { int i; if (lamp >= 3) return; no_breath(f); for (i = 0; i < 3; ++i) f->up[lamp][i] = from[i]; f->up_t[lamp] = 1; ophfx_sparks(f, from, 4, 9.0f); }
void ophfx_stars(OphFx* f, u32 n) { no_breath(f); f->stars = n > FX_STARS ? FX_STARS : n; f->star_t = -1; }
static void aim(OphFx* f, u32 i, const f32* link) {
    f32 x = link ? link[0] : FX_X, z = link ? link[2] : FX_Z, dx, dz, r, lo, hi; if (i & 1) { f32 a = (f32)i * 2.1f + (f32)f->t * 0.033f; x += 230.0f * wwhd_cos(a); z += 230.0f * wwhd_sin(a); }
    dx = x - FX_X; dz = z - FX_Z; r = wwhd_sqrt(dx * dx + dz * dz); if (r < 1) r = 1; if (r < 700.0f) { lo = 0; hi = 270.0f; } else { lo = 1290.0f; hi = 1430.0f; }
    if (r > hi) { x = FX_X + dx / r * hi; z = FX_Z + dz / r * hi; } else if (r < lo) { x = FX_X + dx / r * lo; z = FX_Z + dz / r * lo; } f->sx[i] = x; f->sz[i] = z; fx_floor(x, z, &f->sy[i]); if (r < 700.0f && r > 148.0f) f->sy[i] = 1500.0f;     /* a mark over the edge of the top lies level with the top: never half in the stone */
}
static void stars_step(OphFx* f, const f32* link) {
    u32 i; if (f->stars) ++f->star_t;
    for (i = 0; i < FX_STARS; ++i) {
        s32 t = f->star_t - FX_GAP * (s32)i; f32 spin = (f32)f->t * 0.30f; hide(f, B_STAR + i); hide(f, B_MARK + i); hide(f, B_FILL + i);
        if (i < 3 && f->up_t[i]) {      /* shot out of a lamp, its tail of light below it */
            wwhd_vec down = {0, 0, 1}; wwhd_quat flip = wwhd_quat_mul(turn(spin), wwhd_quat_about(down, WWHD_PI)); f32 y = f->up[i][1] + 46.0f * (f32)f->up_t[i];
            put(f, B_STAR + i, f->up[i][0], y, f->up[i][2], flip, 0.8f); if (++f->up_t[i] > 24) f->up_t[i] = 0; else continue;
        }
        if (i >= f->stars || t < 0) continue;
        if (t == 0) aim(f, i, link);
        if (t < FX_MARK) {              /* the ring is as wide as the danger; the disc fills it: full is the landing */
            f32 in = fx_ease((f32)(t + 1) / 6.0f), full = (f32)t / (f32)FX_MARK; put(f, B_MARK + i, f->sx[i], f->sy[i] + 1.0f, f->sz[i], turn((f32)t * 0.06f), in); put(f, B_FILL + i, f->sx[i], f->sy[i], f->sz[i], fx_q0, 0.05f + 0.95f * full);
        }
        if (t >= FX_MARK - FX_FALL && t < FX_MARK + 4) { f32 h = t < FX_MARK ? 50.0f + (f32)(FX_MARK - t) * 48.0f : 30.0f; put(f, B_STAR + i, f->sx[i], f->sy[i] + h, f->sz[i], turn(spin), t < FX_MARK ? 1.15f : 1.15f - 0.25f * (f32)(t - FX_MARK)); }
        if (t >= FX_MARK && t < FX_MARK + 4) { put(f, B_MARK + i, f->sx[i], f->sy[i] + 1.0f, f->sz[i], turn((f32)t * 0.06f), 1); put(f, B_FILL + i, f->sx[i], f->sy[i], f->sz[i], fx_q0, 1); }     /* as long as it hurts */
        if (t == FX_MARK) { f32 at[3]; at[0] = f->sx[i]; at[1] = f->sy[i] + 20.0f; at[2] = f->sz[i]; ophfx_sparks(f, at, FX_SPARKS, 11.0f); }      /* (no splash: a star falls on stone) */
        if (i + 1 == f->stars && t >= FX_MARK + 5) f->stars = 0;
    }
}

/* ---- the breath */
void ophfx_jet(OphFx* f, const f32 m[3], const f32 d[3]) {
    int i; u32 k = f->pn % FX_PUFFS, n; wwhd_vec a = {0, 1, 0}, v = {d[0], d[1], d[2]}, s = wwhd_unit(wwhd_cross(a, v)), u = wwhd_cross(v, s); f32 r1, r2; ++f->pn; ++f->jet_t; n = f->pn * 7u;
    r1 = (fx_rnd(n) - 0.5f) * 0.16f; r2 = (fx_rnd(n + 1) - 0.5f) * 0.12f; f->pv[k][0] = (v.x + s.x * r1 + u.x * r2) * FX_PUFF_V; f->pv[k][1] = (v.y + s.y * r1 + u.y * r2) * FX_PUFF_V; f->pv[k][2] = (v.z + s.z * r1 + u.z * r2) * FX_PUFF_V;
    for (i = 0; i < 3; ++i) f->px[k][i] = m[i]; f->pt[k] = 1;
}
static void frost_at(OphFx* f, f32 x, f32 y, f32 z) {
    u32 i; for (i = 0; i < FX_FROST; ++i) if (f->ft[i] && f->ft[i] < FX_FROST_T - 20) { f32 dx = f->fx[i][0] - x, dz = f->fx[i][2] - z; if (dx * dx + dz * dz < 88.0f * 88.0f) return; }
    for (i = 0; i < FX_FROST && f->ft[i]; ++i) {} if (i == FX_FROST) return; f->fx[i][0] = x; f->fx[i][1] = y; f->fx[i][2] = z; f->ft[i] = 1;
}
static void breath_step(OphFx* f) {
    u32 i; for (i = 0; i < FX_PUFFS; ++i) {
        f32* p = f->px[i], *v = f->pv[i], y; wwhd_vec up = {0, 1, 0}; if (!f->pt[i]) { hide(f, B_PUFF + i); continue; }
        p[0] += v[0]; p[1] += v[1]; p[2] += v[2];
        if (fx_floor(p[0], p[2], &y) && p[1] < y + 34.0f) { p[1] = y + 34.0f; if (v[1] < 0) { v[1] = 0; frost_at(f, p[0], y, p[2]); } else if (f->pt[i] < FX_PUFF_T - 1) frost_at(f, p[0], y, p[2]); }
        put(f, B_PUFF + i, p[0], p[1], p[2], wwhd_quat_look(wwhd_unit((wwhd_vec){v[0], v[1], v[2]}), up), f->pt[i] > FX_PUFF_T - 3 ? 1.6f - 0.4f * (f32)(f->pt[i] - FX_PUFF_T + 3) : 0.55f + 0.10f * (f32)f->pt[i]);
        if (++f->pt[i] > FX_PUFF_T) f->pt[i] = 0;
    }
    for (i = 0; i < FX_FROST; ++i) {
        s32 t = f->ft[i]; if (!t) { hide(f, B_FROST + i); continue; }
        put(f, B_FROST + i, f->fx[i][0], f->fx[i][1] + 0.2f * (f32)i * 0.5f, f->fx[i][2], turn((f32)i * 1.7f), 1.55f * fx_ease((f32)t / 5.0f) * fx_ease((f32)(FX_FROST_T - t) / 14.0f)); if (++f->ft[i] > FX_FROST_T) f->ft[i] = 0;
    }
}

static f32 fx_atan2(f32 y, f32 x) { f32 ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, t, a; if (ax + ay < 1e-6f) return 0; t = ax > ay ? ay / ax : ax / ay; a = t * (.9998660f + t * t * (-.3302995f + t * t * (.1801410f + t * t * (-.0851330f + t * t * .0208351f)))); if (ay > ax) a = WWHD_PI / 2 - a; if (x < 0) a = WWHD_PI - a; return y < 0 ? -a : a; }
/* ---- the water's reaction: nothing here hurts. Ridges are solid pieces that stand in the water: the deeper they are sunk, the lower the wave */
#define FX_RING_T 84
#define FX_RING_H 43.0f            /* the ring's ridge over its foot, at radius 200 */
static f32 ring_r(s32 t, f32 size) { f32 u = (f32)t; return 55.0f * size + 17.0f * u - 0.055f * u * u; }                            /* 5 m a second at first, 2.4 at last */
static f32 ring_h(s32 t, f32 size, f32 r) { return 44.0f * size * fx_ease((f32)t / 5.0f) * fx_ease((f32)(FX_RING_T - t) / 34.0f) / (1.0f + r / 260.0f); }
static void ring_at(OphFx* f, f32 x, f32 z, f32 size, s32 wait) { u32 i, k = f->rn % FX_RINGS; for (i = 0; i < FX_RINGS && f->ring[k].t; ++i) k = (k + 1) % FX_RINGS; if (i == FX_RINGS && size < .5f) return; f->rn = k + 1; f->ring[k].x = x; f->ring[k].z = z; f->ring[k].size = size; f->ring[k].t = 1 - wait; if (!f->ring[k].t) f->ring[k].t = 1; f->ring[k].laps = 0; }
static void foam_at(OphFx* f, f32 x, f32 z, f32 r, s32 len) { u32 k = f->mn++ % FX_FOAMS; f->foam[k].x = x; f->foam[k].z = z; f->foam[k].r = r; f->foam[k].a = (f32)f->mn * 1.9f; f->foam[k].t = 1; f->foam[k].len = len; }
static void drop_at(OphFx* f, f32 x, f32 z, f32 size, s32 wait) { u32 k = f->dn++ % FX_DROPS; f->drop[k].x = x; f->drop[k].z = z; f->drop[k].size = size; f->drop[k].t = wait + 1; }
static u32 open_water(f32 x, f32 z) { f32 dx = x - FX_X, dz = z - FX_Z, r2 = dx * dx + dz * dz; return r2 > 350.0f * 350.0f && r2 < 1190.0f * 1190.0f; }
static void pillar_at(f32 x, f32 z, f32 a, f32 b) { static f32 p[3]; p[0] = x; p[1] = FX_WATER; p[2] = z; wwhd_ky_water_pillar(p, a, b, 0); }
void ophfx_ring(OphFx* f, f32 x, f32 z, f32 size) { ring_at(f, x, z, size, 0); if (size > .6f) ring_at(f, x, z, size * .55f, 9); }
void ophfx_sea(OphFx* f, u32 round) { f->sea = round ? 3 : 0; if (round) ophfx_light(1); if (round && f->tint != round) { static const f32 k[4][3] = {{1, 1, 1}, {1, 1, 1}, {.92f, 1.04f, 1.12f}, {.72f, .66f, .86f}}; u32 r = round > 3 ? 3 : round; f->tint = round; wwhd_actor_material_color(f->h, "glint", k[r][0], k[r][1], k[r][2]); wwhd_actor_material_color(f->h, "swell", k[r][0], k[r][1], k[r][2]); } }
void ophfx_boil(OphFx* f, f32 x, f32 z, f32 k) { if (!f->boil_t) f->bh = 0; f->bx = x; f->bz = z; f->bk = fx_clamp(k, 0, 1); f->boil_t = 4; }
void ophfx_breach(OphFx* f, f32 x, f32 z, f32 size) {
    u32 i; f->boil_t = 0; f->bh = 0; pillar_at(x, z, 1.6f * size, 1.0f); ring_at(f, x, z, size, 0); ring_at(f, x, z, size * .55f, 10); foam_at(f, x, z, 150.0f * size, 100);
    for (i = 0; i < 5; ++i) { f32 a = 1.257f * (f32)i + 6.28f * fx_rnd(f->dn), r = (130.0f + 130.0f * fx_rnd(f->dn + 7)) * size; drop_at(f, x + r * wwhd_cos(a), z + r * wwhd_sin(a), .35f + .3f * fx_rnd(f->dn + 3), 16 + (s32)(14.0f * fx_rnd(f->dn + 5))); }
}
u32 ophfx_exit(wwhd_actor_handle o, f32 out[3]) {
    static f32 m[12]; static char n[8] = {'s', 'p', 'i', 'n', 'e', 0, 0, 0}; f32 px = 0, py = 0, pz = 0; u32 i, b;
    for (i = 0; i < 20; ++i) {
        n[5] = (char)('0' + i / 10); n[6] = (char)('0' + i % 10); b = wwhd_actor_bone(o, n); if (!b || !wwhd_actor_bone_matrix(o, b, m)) return 0;
        if (i && py > FX_WATER && m[7] <= FX_WATER) { f32 k = (py - FX_WATER) / (py - m[7] + .001f); out[0] = px + (m[3] - px) * k; out[1] = FX_WATER; out[2] = pz + (m[11] - pz) * k; return 1; }
        px = m[3]; py = m[7]; pz = m[11]; if (!i && py <= FX_WATER - 60.0f) return 0; if (!i && py <= FX_WATER) { out[0] = px; out[1] = FX_WATER; out[2] = pz; return 1; }
    }
    return 0;
}
void ophfx_breach_of(OphFx* f, wwhd_actor_handle o, f32 size) {
    static f32 w[3]; u32 i; if (!ophfx_exit(o, w)) { static f32 m[12]; if (!wwhd_actor_bone_matrix(o, wwhd_actor_bone(o, "spine00"), m)) return; w[0] = m[3]; w[2] = m[11]; }
    ophfx_breach(f, w[0], w[2], size); pillar_at(w[0], w[2], 2.3f * size, .62f); f->cx = w[0]; f->cz = w[2]; f->csize = size; f->crown_t = 1; for (i = 0; i < 3; ++i) { f32 a = 2.094f * (f32)i + .6f; pillar_at(w[0] + 78.0f * size * wwhd_cos(a), w[2] + 78.0f * size * wwhd_sin(a), .75f * size, .60f); }
}
void ophfx_dive_of(OphFx* f, wwhd_actor_handle o, f32 size) { static f32 w[3]; if (ophfx_exit(o, w)) ophfx_dive(f, w[0], w[2], size); }
void ophfx_dive(OphFx* f, f32 x, f32 z, f32 size) { f->hx = x; f->hz = z; f->hsize = size; f->hole_t = 1; }
void ophfx_wake(OphFx* f, f32 x, f32 z, f32 dx, f32 dz, f32 v) {
    f32 a, every = 4700.0f / fx_clamp(v, 120.0f, 1200.0f); if (v < 40.0f || !open_water(x, z)) return; if ((f32)++f->wake_t < every) return; f->wake_t = 0;
    a = fx_atan2(dx, dz); { u32 k = f->cn++ % FX_CHEVS; f->chev[k].x = x; f->chev[k].z = z; f->chev[k].a = a; f->chev[k].v = fx_clamp(v / 400.0f, .35f, 2.0f); f->chev[k].t = 1; }
    if (f->cn % 2 == 0) foam_at(f, x - dx * 120.0f, z - dz * 120.0f, 45.0f + 25.0f * fx_clamp(v / 400.0f, 0, 2), 70);
}
f32 ophfx_swell(const OphFx* f, f32 x, f32 z) {
    u32 i; f32 h = 1.6f * wwhd_sin((f32)f->t * .045f + x * .006f) + 1.2f * wwhd_sin((f32)f->t * .06f + z * .007f);
    for (i = 0; i < FX_RINGS; ++i) if (f->ring[i].t > 0) { f32 dx = x - f->ring[i].x, dz = z - f->ring[i].z, r = ring_r(f->ring[i].t, f->ring[i].size), d = wwhd_sqrt(dx * dx + dz * dz) - r; if (d > -150.0f && d < 150.0f) h += ring_h(f->ring[i].t, f->ring[i].size, r) * (d < 0 ? 1.0f + d / 150.0f : 1.0f - d / 150.0f); }
    return h;
}
/* where a ring reaches stone: the wall (r 1200; its new rime stands at 1195) and the platform (r about 330), seen from 12 sides each */
static void laps_of(OphFx* f, u32 i) {
    f32 r = f->ring[i].r, h = ring_h(f->ring[i].t, f->ring[i].size, r); u32 k, n = 0; if (h < 5.0f) return;
    for (k = 0; k < 20; ++k) {
        u32 wall = k < 14; f32 a = wall ? .4488f * (f32)k + .2f : 1.0472f * (f32)k + .5236f, R = wall ? 1191.0f : 316.0f, x = FX_X + R * wwhd_cos(a), z = FX_Z + R * wwhd_sin(a), dx, dz, d; u32 j; if (f->ring[i].laps >> k & 1) continue;
        dx = x - f->ring[i].x; dz = z - f->ring[i].z; d = wwhd_sqrt(dx * dx + dz * dz); if (d > r || d < r - 60.0f) { if (d <= r - 60.0f) f->ring[i].laps |= 1u << k; continue; }
        if (!wall && dx * wwhd_cos(a) + dz * wwhd_sin(a) > 0) { f->ring[i].laps |= 1u << k; continue; }          /* the platform's far side lies in its shadow */
        f->ring[i].laps |= 1u << k; for (j = 0; j < FX_LAPS && f->lap[j].t; ++j) {} if (j == FX_LAPS || n++ > 1) continue;
        f->lap[j].x = x; f->lap[j].z = z; f->lap[j].a = wall ? a : a + WWHD_PI; f->lap[j].size = fx_clamp(h / 20.0f, .35f, 1.15f); f->lap[j].t = 1;
    }
}
static u32 water_on(const OphFx* f) {
    u32 i, on = 0; for (i = 0; i < FX_RINGS; ++i) if (f->ring[i].t) on |= M_SWELL; for (i = 0; i < FX_LAPS; ++i) if (f->lap[i].t) on |= M_SWELL; for (i = 0; i < FX_CHEVS; ++i) if (f->chev[i].t) on |= M_SWELL; if (f->boil_t || f->crown_t) on |= M_SWELL;
    for (i = 0; i < FX_FOAMS; ++i) if (f->foam[i].t) on |= M_LACE; if (f->hole_t) on |= M_LACE; if (f->sea) on |= M_GLINT; for (i = 0; i < FX_DROPS; ++i) if (f->drop[i].t) on |= 0x40000000u; return on;
}
static void water_step(OphFx* f) {
    u32 i; f32 w = (f32)f->t;
    if (f->boil_t) {                /* he is coming: a low hill of water that shakes; it sinks back when nobody calls any more */
        f32 want = --f->boil_t > 0 ? f->bk : 0, s; f->bh += (want - f->bh) * .18f; s = .55f + .6f * f->bh; if (f->boil_t == 0 && f->bh > .04f) f->boil_t = 1;
        put(f, W_BULGE, f->bx, FX_WATER - 62.0f * s + 1.0f + (22.0f + 3.5f * wwhd_sin(w * 1.15f)) * f->bh + 8.0f * f->bh, f->bz, turn(.35f * wwhd_sin(w * .23f)), s * (1.0f + .035f * wwhd_sin(w * .9f) * f->bh));
        if (f->t % (f->bh > .6f ? 9u : 15u) == 0 && f->bh > .12f) ring_at(f, f->bx, f->bz, .16f + .20f * f->bh, 0);
        if (f->bh > .45f && f->t % 6 == 0) { f32 a = 6.28f * fx_rnd(f->t); fx_splash(0x23, f->bx + 90.0f * wwhd_cos(a), FX_WATER + 6.0f, f->bz + 90.0f * wwhd_sin(a), .3f + .35f * f->bh, 2); }
    }
    if (f->crown_t) {               /* while he rises the water keeps springing up round him, weaker and weaker */
        s32 t = f->crown_t++; if (t % 8 == 0) { f32 a = 2.4f * (f32)(t / 4), r = 95.0f * f->csize; fx_splash(0x23, f->cx + r * wwhd_cos(a), FX_WATER + 6.0f, f->cz + r * wwhd_sin(a), f->csize * (1.1f - .022f * (f32)t), 2); }
        if (t == 12 || t == 24) pillar_at(f->cx, f->cz, 2.1f * f->csize, t == 12 ? .40f : .24f); if (t > 34) f->crown_t = 0;
    }
    if (f->hole_t) {                /* the hole he leaves, then the water closes over it */
        s32 t = f->hole_t++; f32 s = f->hsize; if (t == 1) { ring_at(f, f->hx, f->hz, s * .8f, 2); foam_at(f, f->hx, f->hz, 130.0f * s, 120); }
        put(f, W_HOLE, f->hx, FX_WATER + 2.5f, f->hz, turn((f32)t * .16f), 1.25f * s * fx_ease((f32)t / 4.0f) * fx_ease((f32)(20 - t) / 13.0f) + .001f);
        if (t == 9) { pillar_at(f->hx, f->hz, 1.15f * s, .85f); ring_at(f, f->hx, f->hz, s * .5f, 4); } if (t > 12 && t % 8 == 0) { f32 a = 6.28f * fx_rnd(f->t), r = 70.0f * s * fx_rnd(f->t + 9); fx_splash(0x3D, f->hx + r * wwhd_cos(a), FX_WATER + 3.0f, f->hz + r * wwhd_sin(a), .35f, 0); }
        if (t > 64) f->hole_t = 0;
    }
    for (i = 0; i < FX_RINGS; ++i) if (f->ring[i].t) {
        s32 t = f->ring[i].t; if (t < 0) { ++f->ring[i].t; if (!f->ring[i].t) f->ring[i].t = 1; continue; }
        { f32 r = f->ring[i].r = ring_r(t, f->ring[i].size), h = ring_h(t, f->ring[i].size, r), s = r / 200.0f; put(f, W_RING + i, f->ring[i].x, FX_WATER + h - FX_RING_H * s, f->ring[i].z, turn((f32)i * 1.3f + w * .004f), s); laps_of(f, i); }
        if (++f->ring[i].t > FX_RING_T) f->ring[i].t = 0;
    }
    for (i = 0; i < FX_FOAMS; ++i) if (f->foam[i].t) {
        s32 t = f->foam[i].t; f32 k = fx_ease((f32)t / 9.0f) * (.75f + .35f * (f32)t / (f32)f->foam[i].len), sink = fx_ease((f32)(t - f->foam[i].len + 26) / 26.0f); put(f, W_FOAM + i, f->foam[i].x, FX_WATER + 1.5f + .3f * (f32)i - 6.5f * sink * sink, f->foam[i].z, turn(f->foam[i].a + (f32)t * .006f), k * f->foam[i].r / 100.0f);
        if (++f->foam[i].t > f->foam[i].len) f->foam[i].t = 0;
    }
    for (i = 0; i < FX_LAPS; ++i) if (f->lap[i].t) {       /* up the stone in 8 steps, back in 22; foam stays at its foot */
        s32 t = f->lap[i].t; f32 u = t < 9 ? fx_ease((f32)t / 8.0f) : fx_ease((f32)(31 - t) / 22.0f), s = f->lap[i].size, y = wwhd_cos(f->lap[i].a), x = wwhd_sin(f->lap[i].a); wwhd_vec in = {-y, 0, -x}, up = {0, 1, 0};
        put(f, W_LAP + i, f->lap[i].x, FX_WATER - 46.0f * s * (1.0f - u) , f->lap[i].z, wwhd_quat_look(in, up), s); if (t == 12) foam_at(f, f->lap[i].x - y * 34.0f, f->lap[i].z - x * 34.0f, 42.0f * s + 12.0f, 60); if (++f->lap[i].t > 31) f->lap[i].t = 0;
    }
    for (i = 0; i < FX_CHEVS; ++i) if (f->chev[i].t) {     /* the wake's ridges open and sink */
        s32 t = f->chev[i].t; f32 v = f->chev[i].v, s = (.55f + .022f * (f32)t) * (.8f + .25f * v), h = (6.0f + 7.5f * v) * fx_ease((f32)t / 5.0f) * fx_ease((f32)(44 - t) / 34.0f), x = wwhd_sin(f->chev[i].a), y = wwhd_cos(f->chev[i].a); wwhd_vec ahead = {x, 0, y}, up = {0, 1, 0};
        put(f, W_CHEV + i, f->chev[i].x, FX_WATER + h - 20.0f * s, f->chev[i].z, wwhd_quat_look(ahead, up), s); if (++f->chev[i].t > 44) f->chev[i].t = 0;
    }
    for (i = 0; i < FX_DROPS; ++i) if (f->drop[i].t && --f->drop[i].t == 0 && open_water(f->drop[i].x, f->drop[i].z)) { fx_splash(0x3D, f->drop[i].x, FX_WATER + 3.0f, f->drop[i].z, f->drop[i].size, 0); fx_splash(0x23, f->drop[i].x, FX_WATER + 4.0f, f->drop[i].z, f->drop[i].size * .6f, 1); }
    if (f->sea) { --f->sea; for (i = 0; i < FX_BANDS; ++i) put(f, W_BAND + i, FX_X, FX_WATER + .6f + 2.3f * wwhd_sin(w * .034f + 1.7f * (f32)i), FX_Z, turn((i & 1 ? -1.0f : 1.0f) * w * (.0016f - .0002f * (f32)i)), 1); }
}

/* ---- sparks and pieces */
void ophfx_sparks(OphFx* f, const f32 at[3], u32 n, f32 up) {
    u32 k; while (n--) { k = f->kn++ % FX_SPARKS; { f32 a = 6.2832f * fx_rnd(f->kn * 3u), v = 4.0f + 7.0f * fx_rnd(f->kn * 3u + 1); int i; for (i = 0; i < 3; ++i) f->kx[k][i] = at[i]; f->kv[k][0] = v * wwhd_cos(a); f->kv[k][2] = v * wwhd_sin(a); f->kv[k][1] = up * (0.45f + 0.55f * fx_rnd(f->kn * 3u + 2)); f->kt[k] = 1; } }
}
static void sparks_step(OphFx* f) {
    u32 i; for (i = 0; i < FX_SPARKS; ++i) {
        f32 y; if (!f->kt[i]) { hide(f, B_SPARK + i); continue; }
        f->kx[i][0] += f->kv[i][0]; f->kx[i][1] += f->kv[i][1]; f->kx[i][2] += f->kv[i][2]; f->kv[i][1] -= 1.1f; if (fx_floor(f->kx[i][0], f->kx[i][2], &y) && f->kx[i][1] < y + 4.0f && f->kv[i][1] < 0) f->kv[i][1] *= -0.45f;
        put(f, B_SPARK + i, f->kx[i][0], f->kx[i][1], f->kx[i][2], turn((f32)f->kt[i] * 0.5f + (f32)i), 1.5f * fx_ease((f32)(18 - f->kt[i]) / 9.0f)); if (++f->kt[i] > 17) f->kt[i] = 0;
    }
}
void ophfx_piece(OphFx* f, u32 which, const f32 m[12]) {
    static const f32 V[OPHFX_PIECES][2] = {{11, 21}, {-9, 17}, {14, 19}, {-13, 22}, {7, 14}}; f32 dx, dz, r; if (which >= OPHFX_PIECES) return;
    f->dx[which][0] = m[3]; f->dx[which][1] = m[7]; f->dx[which][2] = m[11]; dx = m[3] - FX_X; dz = m[11] - FX_Z; r = wwhd_sqrt(dx * dx + dz * dz); if (r < 1) r = 1;
    f->dv[which][0] = -dz / r * V[which][0] + dx / r * 3.0f; f->dv[which][1] = V[which][1]; f->dv[which][2] = dx / r * V[which][0] + dz / r * 3.0f; f->dt[which] = 1;
}
static void pieces_step(OphFx* f) {
    static const f32 W[OPHFX_PIECES][2] = {{0.19f, 0.8f}, {0.26f, 0.5f}, {0.33f, 0.9f}, {0.17f, 0.6f}, {0.30f, 0.7f}}; u32 i;
    for (i = 0; i < OPHFX_PIECES; ++i) {
        f32* p = f->dx[i], *v = f->dv[i]; wwhd_vec ax = {0.6f, 0, 0.8f}; if (!f->dt[i]) { hide(f, B_PIECE + i); continue; }
        p[0] += v[0]; p[1] += v[1]; p[2] += v[2]; v[1] -= 1.1f; ax.y = W[i][1]; ax = wwhd_unit(ax); put(f, B_PIECE + i, p[0], p[1], p[2], wwhd_quat_about(ax, (f32)f->dt[i] * W[i][0]), 1);
        if (v[1] < 0 && p[1] < FX_WATER && p[1] - v[1] >= FX_WATER) { static const f32 heavy[OPHFX_PIECES] = {.8f, .5f, .6f, .9f, .35f}; fx_splash(0x23, p[0], FX_WATER, p[2], 1.2f, 3); ophfx_ring(f, p[0], p[2], heavy[i]); }
        if (++f->dt[i] > 75 || p[1] < FX_WATER - 300.0f) f->dt[i] = 0;
    }
}

/* ---- what hurts: the same numbers the pieces are placed with. `from`: the way the danger goes, unit */
static u32 danger(const OphFx* f, const f32* l, wwhd_vec* from) {
    u32 i; f32 y; fx_floor(l[0], l[2], &y); y = l[1];
    if (f->wave && f->w > 150.0f && f->w < 1200.0f) {
        f32 s = (l[0] - FX_X) * f->uz - (l[2] - FX_Z) * f->ux - f->s0, side = s < 0 ? -s : s, way = (l[0] - f->ix) * f->ux + (l[2] - f->iz) * f->uz, d = way - front(f, side);
        if (side > FX_LANE && front(f, side) > 30.0f && side < FX_LANE + 110.0f * (FX_WAVES / 2) && d > -75.0f && d < 75.0f && y < 1500.0f + 95.0f) { from->x = f->ux; from->y = 0; from->z = f->uz; return OPHFX_WAVE; }
    }
    for (i = 0; i < FX_STARS; ++i) { s32 t = f->star_t - FX_GAP * (s32)i; if (i < f->stars && t >= FX_MARK && t < FX_MARK + 4) { f32 dx = l[0] - f->sx[i], dz = l[2] - f->sz[i]; if (dx * dx + dz * dz < (FX_STAR_R + 22.0f) * (FX_STAR_R + 22.0f) && y < f->sy[i] + 150.0f) { from->x = 0; from->y = -1; from->z = 0; return OPHFX_STAR; } } }
    for (i = 0; i < FX_PUFFS; ++i) if (f->pt[i] > 3) { f32 dx = l[0] - f->px[i][0], dy = l[1] + 55.0f - f->px[i][1], dz = l[2] - f->px[i][2], r = 26.0f + 2.2f * (f32)f->pt[i] + 24.0f; if (dx * dx + dz * dz < r * r && dy > -85.0f && dy < 85.0f) { wwhd_vec v = {f->pv[i][0], 0, f->pv[i][2]}; *from = wwhd_unit(v); return OPHFX_JET; } }
    return 0;
}
static void show(OphFx* f, u32 on) {
    static const char* const name[14] = {"wave", "foam", "puff", "ice", "frost", "gold", "fill", "spark", "mask", "brass", "bits", "swell", "lace", "glint"}; static const u32 of[14] = {M_WAVE, M_LINE, M_BREATH, M_BREATH, M_BREATH, M_STARS, M_STARS, M_SPARKS, M_PIECES, M_PIECES, M_PIECES, M_SWELL, M_LACE, M_GLINT}; int i;
    if (on == f->shown) return; for (i = 0; i < 14; ++i) if (f->shown == 0xFFFFFFFFu || ((on ^ f->shown) & of[i])) wwhd_actor_material_show(f->h, name[i], (on & of[i]) != 0); f->shown = on;
}
u32 ophfx_step(OphFx* f, wwhd_actor_handle h, const f32* link) {
    u32 i, on = 0, kind = 0; wwhd_vec from = {0, 0, 1}; if (f->magic != FX_MAGIC) return 0; if (h != f->h) find(f, h); ++f->t;
    if (f->wave) on |= M_WAVE; if (f->lane) on |= M_LINE; for (i = 0; i < FX_PUFFS; ++i) if (f->pt[i]) on |= M_BREATH; for (i = 0; i < FX_FROST; ++i) if (f->ft[i]) on |= M_BREATH; if (f->stars || f->up_t[0] || f->up_t[1] || f->up_t[2]) on |= M_STARS;
    for (i = 0; i < FX_SPARKS; ++i) if (f->kt[i]) on |= M_SPARKS; for (i = 0; i < OPHFX_PIECES; ++i) if (f->dt[i]) on |= M_PIECES;
    on |= water_on(f); if (!on && !f->shown) return 0;                              /* nothing to show: nothing to do */
    for (i = 0; i < FX_BONES; ++i) hide(f, i); if (on & ~(u32)(M_WAVE | M_LINE | M_BREATH | M_STARS | M_SPARKS | M_PIECES)) water_step(f);
    /* breath and stars share bones: the stars have them, then what is left of the frost waits out of sight; sparks have theirs behind both */
    if (on & (M_WAVE | M_LINE)) wave_step(f);
    if (on & M_BREATH) breath_step(f);
    if (on & M_STARS) { stars_step(f, link); on &= ~(u32)M_BREATH; }
    if (on & M_SPARKS) sparks_step(f);
    if (on & M_PIECES) pieces_step(f);
    for (i = 0; i < FX_SPARKS; ++i) if (f->kt[i]) on |= M_SPARKS;
    if (link && (kind = danger(f, link, &from))) { wwhd_vec at = {link[0] - from.x * 60.0f, link[1] + 55.0f - from.y * 60.0f, link[2] - from.z * 60.0f}; put(f, B_HIT, at.x, at.y, at.z, fx_q0, 1); }
    on = (on & 63u) | (water_on(f) & 0x1FFu);
    { u32 old = (on | f->shown) & 63u, wet = (on | f->shown) & 448u, was = f->shown; show(f, on); if (was == 0xFFFFFFFFu) old = wet = 1; if ((old || kind || f->hit_on) && !wwhd_actor_pose(h, f->pose, FX_OLD)) wwhd_log("ophion fx: pose refused"); if (wet && !wwhd_actor_pose(h, f->pose + FX_OLD, FX_WATERS)) wwhd_log("ophion fx: water refused"); f->hit_on = kind != 0; }
    return kind;
}

/* SPDX-License-Identifier: MPL-2.0   ophion_body.c: see ophion_body.h */
#include "ophion_body.h"
#define OB_MAGIC 0x4F423031u
#define OB_LINK 61.f          /* between two spine bones (build_a.py SP) */
#define OB_STEP 12.f          /* between two points of the track: 160 of them are 19 m, the body is 13.4 */
#define OB_RING 750.f         /* the swim ring, for a body that starts from nothing */
#define OB_DT (1.f / 30.f)
#define OB_STRIDE 400.f       /* the way he makes with one wave */
#define OB_LENGTH 620.f       /* the length of the wave on the body */
#define OB_NECK (-25.f)       /* the neck's bone under the actor's place, as in the swim clip */
static const char* const extra_name[OB_EXTRA] = {"ringO", "ringI", "pecL", "pecR", "pecLa", "pecRa", "tailU", "tailD"};
/* the points on their bones, in the bone's own axes (+z ahead, +y up), from the model's script */
static const char* const point_bone[OB_POINTS] = {"gem", "spine03", "spine08", "spine13", "head", "head"};
static const f32 point_at[OB_POINTS][3] = {{0, 0, 0}, {0, 121.7, -57.9}, {0, 109.6, -57.9}, {0, 90.4, -57.9}, {0, -55, 220}, {0, -10, 10}};

static inline wwhd_vec vec(f32 x, f32 y, f32 z) { wwhd_vec v = {x, y, z}; return v; }
static inline f32 clamp(f32 v, f32 lo, f32 hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline f32 ease(f32 t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }
static wwhd_vec neck_of(wwhd_vec pos) { pos.y += OB_NECK; return pos; }

static wwhd_vec about(wwhd_vec v, wwhd_vec a, f32 t) { f32 c = wwhd_cos(t), s = wwhd_sin(t); return wwhd_add(wwhd_add(wwhd_scaled(v, c), wwhd_scaled(wwhd_cross(a, v), s)), wwhd_scaled(a, wwhd_dot(a, v) * (1 - c))); }
/* the angle from u to v about a (all unit, u and v across a), by a short series of halvings instead of an arc tangent */
static f32 between(wwhd_vec u, wwhd_vec v, wwhd_vec a) {
    f32 s = wwhd_dot(wwhd_cross(u, v), a), c = wwhd_dot(u, v), k = 1, n; int i; if (s == 0 && c < 0) return WWHD_PI;
    for (i = 0; i < 3; ++i) { n = wwhd_sqrt(s * s + c * c); if (n < 1e-5f) return 0; s /= n; c /= n; c += 1; k *= 2; if (c < 1e-4f) c = 1e-4f; }   /* tan(x/2) = s / (1 + c) */
    n = s / c; return clamp(k * (n - n * n * n / 3 + n * n * n * n * n / 5), -WWHD_PI, WWHD_PI);
}
/* ---- the track */
static void lay(OphionBody* b, wwhd_vec p) { b->head = (b->head + 1) % OB_TRACK; b->track[b->head] = p; if (b->count < OB_TRACK) ++b->count; }
static void lay_ring(OphionBody* b, wwhd_vec neck, f32 yaw) {      /* as if he had swum the ring to here, its middle on his left */
    int i; f32 cx = neck.x + OB_RING * wwhd_cos(yaw), cz = neck.z - OB_RING * wwhd_sin(yaw);
    b->count = 0; b->head = 0; b->off = vec(0, 0, 0);
    for (i = OB_TRACK - 1; i >= 0; --i) { f32 a = yaw - (f32)i * OB_STEP / OB_RING; lay(b, vec(cx - OB_RING * wwhd_cos(a), neck.y, cz + OB_RING * wwhd_sin(a))); }
}
static int lay_body(OphionBody* b, wwhd_actor_handle h, wwhd_vec neck) {   /* from where the bones really are: 0 when that can't be told */
    static wwhd_vec p[OB_SPINE + 1]; int i, n = 0; f32 left;
    for (i = 0; i < OB_SPINE; ++i) {
        if (!wwhd_actor_bone_matrix(h, b->spine[i], b->m)) return 0;
        p[i] = vec(b->m[3], b->m[7], b->m[11]);
        if (i && (wwhd_length(wwhd_sub(p[i], p[i - 1])) > 2 * OB_LINK || wwhd_length(wwhd_sub(p[i], p[i - 1])) < 0.3f * OB_LINK)) return 0;
    }
    if (wwhd_length(wwhd_sub(p[0], neck)) > 250.f) return 0;                 /* the actor has been put somewhere else */
    p[OB_SPINE] = wwhd_add(p[OB_SPINE - 1], wwhd_sub(p[OB_SPINE - 1], p[OB_SPINE - 2]));
    b->off = wwhd_sub(p[0], neck); b->count = 0; b->head = 0;
    /* points every OB_STEP from the neck to the tail, then laid in the order he swam them */
    static wwhd_vec q[OB_TRACK]; wwhd_vec at = p[0], d = wwhd_unit(wwhd_sub(p[OB_SPINE], p[OB_SPINE - 1])); q[n++] = at; i = 1;
    while (n < OB_TRACK) {
        left = OB_STEP;
        while (i <= OB_SPINE) { f32 l = wwhd_length(wwhd_sub(p[i], at)); if (l >= left) break; left -= l; at = p[i++]; }
        at = wwhd_add(at, wwhd_scaled(i <= OB_SPINE ? wwhd_unit(wwhd_sub(p[i], at)) : d, left)); q[n++] = at;
    }
    while (n) lay(b, q[--n]);
    return 1;
}
/* OB_SPINE + 1 points along the track, OB_LINK apart as the crow flies, from the neck back */
static void along(const OphionBody* b, wwhd_vec neck, wwhd_vec* out) {
    u32 i = 0; int k; wwhd_vec a = neck, c = b->track[b->head]; out[0] = neck;
    for (k = 1; k <= OB_SPINE; ++k) {
        wwhd_vec from = out[k - 1]; int guard = OB_TRACK;
        while (wwhd_length(wwhd_sub(c, from)) < OB_LINK && guard--) {
            a = c;
            if (++i < b->count) c = b->track[(b->head + OB_TRACK - i) % OB_TRACK];
            else c = wwhd_add(c, wwhd_scaled(wwhd_unit(wwhd_sub(c, from)), OB_LINK));
        }
        {   /* the sphere round the last bone cuts the piece a..c */
            wwhd_vec d = wwhd_sub(c, a), f = wwhd_sub(a, from); f32 A = wwhd_dot(d, d), B = wwhd_dot(f, d), C = wwhd_dot(f, f) - OB_LINK * OB_LINK, q = B * B - A * C;
            f32 t = A > 1e-3f ? (-B + wwhd_sqrt(q > 0 ? q : 0)) / A : 1; out[k] = wwhd_add(a, wwhd_scaled(d, clamp(t, 0, 1)));
        }
    }
}

/* ---- the blow: a push that runs to the tail at 13 m/s and rings out */
static f32 whip(const OphionBody* b, int k) {
    f32 t = b->hit_t - (f32)k * OB_LINK / 1300.f, e; if (b->hit_t < 0 || t <= 0) return 0;
    e = 1 - t / 0.75f; if (e <= 0) return 0;
    return b->hit_k * e * e * wwhd_sin(t * 2 * WWHD_PI * 2.6f) * (0.55f + 0.45f * (f32)k / OB_SPINE);
}
static void own_turn(wwhd_bone_pose* p, u32 bone, f32 pitch, f32 yaw, f32 weight) {   /* on top of the clip, about the bone's own axes */
    p->bone = bone; p->flags = 0; p->weight = weight; wwhd_pose_turn(p, wwhd_quat_mul(wwhd_quat_about(vec(0, 1, 0), yaw), wwhd_quat_about(vec(1, 0, 0), pitch)));
}
static void spring(f32* x, f32* v, f32 push, f32 w, f32 damp) { *v += (-w * w * *x - 2 * damp * w * *v) * OB_DT + push; *x += *v * OB_DT; *x = clamp(*x, -0.7f, 0.7f); }

void ophion_body_start(OphionBody* b, wwhd_actor_handle h, u32 restored) {
    int i;
    for (i = 0; i < OB_SPINE; ++i) { char n[8] = "spine00"; static char name[8]; n[5] = (char)('0' + i / 10); n[6] = (char)('0' + i % 10); { int k; for (k = 0; k < 8; ++k) name[k] = n[k]; } b->spine[i] = wwhd_actor_bone(h, name); }
    for (i = 0; i < OB_EXTRA; ++i) b->extra[i] = wwhd_actor_bone(h, extra_name[i]);
    for (i = 0; i < OB_POINTS; ++i) b->pbone[i] = wwhd_actor_bone(h, point_bone[i]);
    b->ready = b->spine[0] != 0;
    b->magic = OB_MAGIC; b->count = 0; b->head = 0; b->hold = 0; b->follow = 0; b->steps = restored ? 1 : 0; b->last = 0; b->speed = 400; b->wave = 0; b->turn = 0; b->fresh = 0; b->hit_t = -1; b->hit_side = b->hit_k = 0;
    b->off = vec(0, 0, 0); b->at = vec(0, 1e6f, 0); b->yaw = 0; b->was[0] = b->was[1] = 0; for (i = 0; i < OB_SPINE; ++i) b->kept[i] = 0; for (i = 0; i < 4; ++i) b->lag[i] = b->lagv[i] = 0;
}
void ophion_body_hit(OphionBody* b, f32 side, f32 strength) { b->hit_t = 0; b->hit_side = side; b->hit_k = strength; }
void ophion_body_gone(OphionBody* b, wwhd_actor_handle h) { int i; b->hold = 0; b->follow = 0; b->hit_t = -1; for (i = 0; i < OB_SPINE + OB_EXTRA; ++i) { b->pose[i].bone = i < OB_SPINE ? b->spine[i] : b->extra[i - OB_SPINE]; b->pose[i].flags = 0; b->pose[i].weight = 0; } wwhd_actor_pose(h, b->pose, OB_SPINE + OB_EXTRA); }
u32 ophion_body_point(OphionBody* b, wwhd_actor_handle h, u32 which, f32 out[3]) {
    const f32* p; int i; if (which >= OB_POINTS || !b->pbone[which] || !wwhd_actor_bone_matrix(h, b->pbone[which], b->m)) return 0;
    p = point_at[which]; for (i = 0; i < 3; ++i) out[i] = b->m[4 * i] * p[0] + b->m[4 * i + 1] * p[1] + b->m[4 * i + 2] * p[2] + b->m[4 * i + 3]; return 1;
}

void ophion_body_step(OphionBody* b, wwhd_actor_handle h, wwhd_vec pos, f32 yaw, u32 follow) {
    static wwhd_vec p[OB_SPINE + 1], side[OB_SPINE]; wwhd_vec neck = neck_of(pos), up = vec(0, 1, 0); int k, n = 0, take = 0; f32 v, dyaw, sn = wwhd_sin(yaw), cs = wwhd_cos(yaw);
    if (!b->ready || b->magic != OB_MAGIC) return;
    /* not called for a while (a freeze, a scene, a state): begin again from the bones */
    { u32 now = wwhd_logic_step(); if (b->last && now - b->last > 1) { b->follow = 0; b->at = vec(0, 1e6f, 0); } b->last = now; }
    /* how fast he goes and turns */
    v = wwhd_length(wwhd_sub(neck_of(pos), b->at)) / OB_DT; dyaw = wwhd_wrap(yaw - b->yaw) / OB_DT; if (v > 4000.f) { v = b->speed; dyaw = 0; }
    b->speed += (v - b->speed) * 0.12f; b->turn += (clamp(dyaw, -4, 4) - b->turn) * 0.08f;
    /* the code takes the body over where it is; a clip gets it back over ten steps */
    if (follow && !b->follow) { if (!b->steps || !lay_body(b, h, neck)) lay_ring(b, neck, yaw); b->hold = 1; b->fresh = b->steps ? 1 : 0; take = b->steps != 0; }
    b->follow = follow; if (!follow) b->hold = clamp(b->hold - 1.f / 10, 0, 1);
    if (b->fresh > 0 && !take) b->fresh = clamp(b->fresh - 1.f / 24, 0, 1);
    if (b->hold > 0 && b->fresh > 0) neck = wwhd_add(neck, wwhd_scaled(b->off, ease(b->fresh)));
    if (b->count) {
        if (wwhd_length(wwhd_sub(neck, b->track[b->head])) > 400.f) lay_ring(b, neck, yaw);           /* he was put somewhere else */
        while (wwhd_length(wwhd_sub(neck, b->track[b->head])) >= OB_STEP) lay(b, wwhd_add(b->track[b->head], wwhd_scaled(wwhd_unit(wwhd_sub(neck, b->track[b->head])), OB_STEP)));
    }
    b->at = neck_of(pos); b->yaw = yaw; ++b->steps;
    b->wave += 2 * WWHD_PI * clamp(b->speed / OB_STRIDE, 0.35f, 2.2f) * OB_DT; if (b->wave > 2 * WWHD_PI) b->wave -= 2 * WWHD_PI;
    if (b->hit_t >= 0) { b->hit_t += OB_DT; if (b->hit_t > 1.9f) b->hit_t = -1; }
    if (b->hold > 0 && b->count) {
        f32 calm = clamp(b->speed / 300.f, 0.35f, 1) * (1 - ease(b->fresh));
        along(b, neck, p);
        for (k = 0; k < OB_SPINE; ++k) { wwhd_vec a = wwhd_sub(p[k], p[k + 1]); side[k] = wwhd_unit(vec(a.z, 0, -a.x)); }
        /* the wave and the whip, sideways and a little up and down; then equal pieces again */
        for (k = 1; k <= OB_SPINE; ++k) {
            f32 s = (f32)k * OB_LINK, q = (f32)k / OB_SPINE, amp = (6.f + 40.f * q * (0.5f + 0.5f * q)) * calm, w = wwhd_sin(b->wave - 2 * WWHD_PI * s / OB_LENGTH), z = whip(b, k) * 130.f * (1 - 0.35f * q);
            p[k] = wwhd_add(p[k], wwhd_scaled(side[k < OB_SPINE ? k : OB_SPINE - 1], amp * w + z * b->hit_side)); p[k].y += z * 0.45f + 5.f * wwhd_sin(b->wave * 0.5f - s / 300.f) * q;
        }
        for (k = 1; k <= OB_SPINE; ++k) p[k] = wwhd_add(p[k - 1], wwhd_scaled(wwhd_unit(wwhd_sub(p[k], p[k - 1])), OB_LINK));
        /* from the tail forward, so that a steep neck doesn't turn the skin round */
        for (k = OB_SPINE - 1; k >= 0; --k) {
            wwhd_vec a = wwhd_unit(wwhd_sub(p[k], p[k + 1])), y, l; f32 flat = wwhd_sqrt(a.x * a.x + a.z * a.z), r, q = (f32)k / OB_SPINE, share;
            up = wwhd_sub(up, wwhd_scaled(a, wwhd_dot(up, a))); up = wwhd_unit(up);
if (flat > 0.35f) { y = wwhd_unit(wwhd_sub(vec(0, 1, 0), wwhd_scaled(a, a.y))); up = about(up, a, clamp(between(up, y, a), -1, 1) * 0.35f * (flat - 0.35f)); }
            /* he leans into the turn, the lean runs back through him; and rolls slowly with the wave */
            r = -0.42f * clamp(b->turn, -1.2f, 1.2f) * (1 - 0.5f * q) * (1 - ease(b->fresh)) + 0.20f * calm * wwhd_sin(b->wave - 2 * WWHD_PI * (f32)k * OB_LINK / OB_LENGTH + 1.1f);
            if (take) { wwhd_vec real = up; if (wwhd_actor_bone_matrix(h, b->spine[k], b->m)) { real = vec(b->m[1], b->m[5], b->m[9]); real = wwhd_unit(wwhd_sub(real, wwhd_scaled(a, wwhd_dot(real, a)))); } b->kept[k] = between(up, real, a); }
            r += b->kept[k] * ease(b->fresh);
            /* into the actor's own space */
            l = wwhd_sub(p[k], pos); { wwhd_vec pa = vec(l.x * cs - l.z * sn, l.y, l.x * sn + l.z * cs), aa = vec(a.x * cs - a.z * sn, a.y, a.x * sn + a.z * cs), ua = vec(up.x * cs - up.z * sn, up.y, up.x * sn + up.z * cs);
                wwhd_bone_pose* o = &b->pose[k]; share = ease(b->hold * 1.5f - 0.5f * (b->follow ? q : 1 - q)); if (b->hold >= 1) share = 1;
                o->bone = b->spine[k]; o->flags = WWHD_BONE_REPLACE | WWHD_BONE_ACTOR_SPACE; o->weight = share; wwhd_pose_turn(o, wwhd_quat_mul(wwhd_quat_look(aa, ua), wwhd_quat_about(vec(0, 0, 1), r))); wwhd_pose_place(o, pa); }
        }
    } else for (k = 0; k < OB_SPINE; ++k) {      /* the clip has the body: only the whip on top */
        f32 d = b->hit_t >= 0 ? whip(b, k) - whip(b, k + 1) : 0; own_turn(&b->pose[k], b->spine[k], d * 0.5f, d * 1.3f * b->hit_side, 1); if (d == 0) b->pose[k].flags = 0;
    }
    n = OB_SPINE;
    /* rings and fins: pushed by the neck's turning, they swing back */
    if (wwhd_actor_bone_matrix(h, b->spine[1], b->m)) {
        wwhd_vec a = wwhd_unit(vec(b->m[2], b->m[6], b->m[10])); f32 hx = a.x * cs - a.z * sn, push0, push1;
        push0 = clamp(hx - b->was[0], -0.35f, 0.35f); push1 = clamp(a.y - b->was[1], -0.35f, 0.35f); b->was[0] = hx; b->was[1] = a.y; if (b->steps < 4) push0 = push1 = 0;
        spring(&b->lag[0], &b->lagv[0], -push0 * 7.f - b->turn * 0.10f, 13.f, 0.28f); spring(&b->lag[1], &b->lagv[1], push1 * 8.f, 13.f, 0.28f); spring(&b->lag[2], &b->lagv[2], -push0 * 6.f, 10.f, 0.35f); spring(&b->lag[3], &b->lagv[3], push1 * 7.f + 0.05f * wwhd_sin(b->wave), 10.f, 0.35f);
    }
    own_turn(&b->pose[n++], b->extra[0], b->lag[1], b->lag[0], 1); own_turn(&b->pose[n++], b->extra[1], b->lag[1] * 0.7f, -b->lag[0] * 0.8f, 1);
    own_turn(&b->pose[n++], b->extra[2], b->lag[3], b->lag[2], 1); own_turn(&b->pose[n++], b->extra[3], b->lag[3], b->lag[2], 1);
    own_turn(&b->pose[n++], b->extra[4], b->lag[3] * 0.7f, b->lag[2] * 0.7f, 1); own_turn(&b->pose[n++], b->extra[5], b->lag[3] * 0.7f, b->lag[2] * 0.7f, 1);
    { f32 t = 0.30f * b->hold * wwhd_sin(b->wave - 2 * WWHD_PI * 1500.f / OB_LENGTH); own_turn(&b->pose[n++], b->extra[6], 0, t, 1); own_turn(&b->pose[n++], b->extra[7], 0, t, 1); }
    for (k = n - 1; k >= 0; --k) if (!b->pose[k].bone) { b->pose[k] = b->pose[--n]; }             /* a model without that bone */
    if (!wwhd_actor_pose(h, b->pose, (u32)n)) wwhd_log("ophion body: pose refused");
}

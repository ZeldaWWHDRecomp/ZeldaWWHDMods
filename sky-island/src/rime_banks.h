/* SPDX-License-Identifier: MPL-2.0
 * rime_banks.h: the sound banks of the game's own bosses for our rooms. The game loads a boss's voices only with that boss's room; here they are asked
 * for while a boss of ours is there and given back afterwards. Everything comes from the player's own game: these are its own calls
 * (JAIZelBasic::load1stDynamicWave's loadWave and unloadWave). One piece for all users:
 *   bank_want(bank, who)    every step while `who` (1 Ophion, 2 the Snuffer) needs it; a user who stops asking for a second has let go
 *   bank_ready(bank)        1: its sounds can be heard
 *   banks_step()            once per step, from ophion_step() (Link's step, in every room)
 * Traps: a bank that was there already, or belongs to the new scene, is the game's and is never unloaded; a stage load may have taken one of ours, so
 * the status is looked at again every step; a bank is unloaded only a second after the last request, when its sounds are over.
 * Define RIME_BANKS_BODY in one file. */
#pragma once
void bank_want(u32 bank, u32 who); u32 bank_ready(u32 bank); void banks_step(void);
#ifdef RIME_BANKS_BODY
WWHD_GAME_FUNC(0x02802440, void, bank_g_load, (u32 bank, u32 heap)); WWHD_GAME_FUNC(0x028024CC, s32, bank_g_status, (u32 bank));      /* 0 not there, 1 loading, 2 loaded */
WWHD_GAME_FUNC(0x02812E70, void, bank_g_erase, (u32 bank, u32 a)); WWHD_GAME_FUNC(0x0280203C, void, bank_g_erase_heap, (u32 bank, u32 a)); WWHD_GAME_FUNC(0x02802028, void, bank_g_reset, (u32 bank, u32 a));
#define BANKS 8
static struct { u32 bank, ours; s32 asked[2]; } bk[BANKS]; static u32 bk_scene;
static u32 bank_of_scene(u32 b) {      /* one of the two sets of the scene now */
    u32 s = WWHD_GAME_DATA(0x101FFC78, u32), i, j; if (!s) return 0; i = *(volatile u8*)(s + 0x2A2); j = *(volatile u8*)(s + 0x2A5);
    return *(volatile u8*)(0x1018E3C4 + 2 * i) == b || *(volatile u8*)(0x1018E3C5 + 2 * i) == b || *(volatile u8*)(0x1018E2EC + 2 * j) == b || *(volatile u8*)(0x1018E2ED + 2 * j) == b;
}
void bank_want(u32 bank, u32 who) {
    u32 i, f = BANKS; for (i = 0; i < BANKS; ++i) if (bk[i].bank == bank) { f = i; break; } else if (!bk[i].bank && f == BANKS) f = i;
    if (f == BANKS) return; bk[f].bank = bank; bk[f].asked[who == 2] = 30;
}
u32 bank_ready(u32 bank) { return bank_g_status(bank) == 2; }
void banks_step(void) {
    u32 s = WWHD_GAME_DATA(0x101FFC78, u32), n = s ? *(volatile u32*)(s + 0x38) : 0, fresh = n < bk_scene, i; bk_scene = n; if (!s) return;
    for (i = 0; i < BANKS; ++i) {
        u32 b = bk[i].bank; s32 st_; if (!b) continue; st_ = bank_g_status(b);
        if (bk[i].ours && ((fresh && bank_of_scene(b)) || st_ == 0)) bk[i].ours = 0;                   /* the new scene's own, or the game took it */
        if (bk[i].asked[0] > -30) --bk[i].asked[0]; if (bk[i].asked[1] > -30) --bk[i].asked[1];
        if (bk[i].asked[0] > 0 || bk[i].asked[1] > 0) { if (st_ == 0) { bank_g_load(b, 0); bk[i].ours = !bank_of_scene(b); wwhd_log_int("banks: asked for", (s32)b); } continue; }
        if (bk[i].asked[0] > -30 || bk[i].asked[1] > -30 || st_ == 1) continue;
        if (bk[i].ours && st_ == 2) { bank_g_erase(b, 0); bank_g_erase_heap(b, 0); bank_g_reset(b, (u32)-1); wwhd_log_int("banks: given back", (s32)b); }
        bk[i].bank = bk[i].ours = 0;
    }
}
#endif

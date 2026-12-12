/* SPDX-License-Identifier: MPL-2.0
 * Story A's steps that the port can't see (story helper). #include this in base/isle/mod.c after wwhd_guest.h and call story_step_at(where)
 * once per logic step: where = 1 while Link is on stage isle-warm (after Ophion), 2 while he is in sea room 14 (the Flight Control Platform),
 * 0 elsewhere. story_step() is story_step_at(0).
 * - Ho Ho's first talk is the package's own (an invisible stand-in actor "ho-ho" in front of him, plat.py): its end sets quest "wren" to
 *   step 1, whose trigger starts scene "meet". Nothing for the code to do there.
 * - on isle-warm at step 3 (Wren taken in): step 4, which starts scene "found".
 * - on isle-warm at step 6 (the flight home has ended): the stage changes to sea room 14, point 0 (a scene's stage action can only name the package's own stages).
 * - on the platform at step 6 (flown home): step 7, which starts scene "reunion".
 * The texts are the manifest's (wwhd_quest_step with texts replaces the notebook's, so they are given here as there). */
static void story_step_at(int where) {
    s32 w = wwhd_quest_state("wren");
    if (w == 3 && where == 1) { wwhd_quest_step("wren", 4, "Bring Wren home to Old Man Ho Ho.", "The frozen island"); return; }
    if (w == 6 && where == 1) { static int sent; if (!sent) { sent = 1; wwhd_dComIfGp_setNextStage((u32)"sea", 0, 14, (u32)-1, 0, 0, 1, 0); wwhd_log("story: home to the Flight Control Platform"); } return; }
    if (w == 6 && where == 2) { wwhd_quest_step("wren", 7, "Old Man Ho Ho is counting again.", "Flight Control Platform"); return; }
}
static void story_step(void) { story_step_at(0); }
/* Nine the ferry (ferry.py). story_ferry_point(): the island's spawn for base's lift_off: 3 (the long arrival) on the first flight, then 10 (the
 * short one; a ledge in the clouds whose area starts scene land-isle / land-isle-warm). story_tick(where, l): story_step_at, plus the way down:
 * where = 3 on stage isle, 1 on isle-warm; when Link rides Nine (procedure 169) above y 9000 there (only scene down-* climbs that high) the
 * stage changes to sea room 14, point 0, once per ride. */
static int story_ferry_point(void) { s32 w = wwhd_quest_state("wren"); return w < 3 ? 3 : 10; }
static int story_on_platform;
static void story_tick(int where, u8* l) {
    static int sent;
    story_on_platform = where == 2;
    story_step_at(where == 3 ? 0 : where);
    if ((where == 1 || where == 3) && l) {
        s32 proc = *(volatile s32*)(l + 0x65F0); f32 y = *(volatile f32*)(l + 0x318);
        if (proc == 169 && y > 9000.f) { if (!sent) { sent = 1; wwhd_dComIfGp_setNextStage((u32)"sea", 0, 14, (u32)-1, 0, 0, 1, 0); wwhd_log("story: Nine flies Link down to the Flight Control Platform"); } return; }
    }
    sent = 0;
}
/* Old Man Ho Ho's own talk (daNpcAh_c::getMsg) on the Flight Control Platform before the story has begun: he says his own line, and then the
 * story starts (quest "wren" step 1, whose trigger plays scene "meet" once his box has closed). The stand-in "ho-ho" in front of him
 * (plat.py) gives the same start with his three lines of ours, if A finds it first. */
WWHD_HOOK_RETURN(WWHD_ADDR_daNpcAh_c__getMsg, story_ah_msg, (u8* ah)) {
    (void)ah;
    if (story_on_platform && wwhd_quest_state("wren") == WWHD_QUEST_NEW) { wwhd_quest_step("wren", 1, "Old Man Ho Ho is telling you about his birds.", "Flight Control Platform"); wwhd_log("story: Ho Ho talked: the story begins"); }
}

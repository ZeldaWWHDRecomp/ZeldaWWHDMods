# Veteran Mode

Souls-style combat for The Wind Waker HD. By Crowdite. Shout out to Claude for support

**Experimental:** boss fights are not fully tested yet. Back up your save first.

Works in Normal and Hero Mode.

## Enemies

- 2.5x health. Anything with 1 HP keeps it, so switches and one-hit enemies are unchanged.
- 2x animation speed and 1.5x movement away from Link. The extra movement is added before the game's own wall check, so walls still stop them.
- Melee, dive and leap attacks follow Link until he dodges. ReDeads, Floormasters, Wizzrobes, Seahats, Octorok rocks and bosses keep their own aim. Pauses between attacks are shorter.
- About 1 in 4 attacks shows a red "!" and can't be blocked or parried, only dodged.
- About 1 in 5 of the others is a feint: held back for a moment. Bosses do this too.
- A defeated enemy may leave a Keese (20%), a Fire Keese (15%), a Poe (10%) or a Darknut (5%). These Poes turn solid when you swing at them.
- Bosses keep their normal speed, and some keep their normal health because the game uses it to pick phases.
- The Bokoblin's jump kick keeps its normal speed, but follows Link in the air.

## Link

- Takes 2x damage in Normal Mode and 3x in Hero Mode, from everything that costs hearts.
- Has a stamina wheel in fights. Swings cost 10, dodges 20, blocks 45, spin attacks 50 and jump attacks 33.4, from a starting total of 100. Items cost stamina too.
- A block stops half the damage. Blocking without enough stamina disables the shield for 15 seconds.
- Tapping the shield just before a hit parries it for free.
- Running out of stamina means 10 seconds without attacking, dodging, blocking or parrying.
- Hearts raise the total, up to 200 with all 20. The wheel changes color at 9, 15 and 20 hearts.
- Dying costs 25 rupees.

## Phantom ambush

Every 5 minutes, after a 15 second warning, a phantom appears a good way off and hunts Link for 30 seconds. A spin costs 1 heart. He floats after Link, up and down too, and only vanishes when time runs out or he is beaten. Five hits get rid of him. He stays away at sea, in water, in cutscenes, in boss fights, in Ganon's Tower and until Link has a sword.

## Options

- **Enemy idle time:** seconds between attacks (0.5)
- **Stamina with all 20 hearts:** 200
- **Phantom ambush damage:** hearts per hit (1)

Restart the game after changing one.

## Known limits

- Boss fights are not fully tested. (Boss fights will be heavily updated in the next update)
- An enemy frozen in a feint or a "!" can't be hit until it moves again.

## Game functions hooked

`attackCheck_025192A8`, `bwd_execute`, `dBgS_Acch_CrrPos`, `dCcS_ChkShield`, `daAM2_Execute`, `daAM_Execute`, `daArrow_c__arrowShooting`, `daBL_Execute`, `daBO_Execute`, `daBPW_Execute`, `daBb_Execute`, `daBdk_Execute`, `daBgn2_Execute`, `daBgn_Execute`, `daBk_Execute`, `daBmdfoot_Execute`, `daBst_Execute`, `daBtd_Execute`, `daCC_Execute`, `daFganon_Execute`, `daFmExecute`, `daGM_Execute`, `daGnd_Execute`, `daGyExecute`, `daKS_Execute`, `daKi_Execute`, `daMo2_Execute`, `daMt_Execute`, `daNZ_Execute`, `daOQ_Execute`, `daPH_Execute`, `daPt_Execute`, `daPy_lk_c__changeSpecialBattle`, `daPy_lk_c__checkRestHPAnime`, `daPy_lk_c__commonProcInit`, `daPy_lk_c__execute`, `daPy_lk_c__posMoveFromFootPos`, `daPy_lk_c__procCrouchDefenseSlip_init`, `daPy_lk_c__procGuardSlip_init`, `daPy_lk_c__setNormalSpeedF`, `daPy_lk_c__setSpecialBattle`, `daPy_lk_c__throwBoomerang`, `daSt_Execute`, `daTn_Execute`, `daWZ_Execute`, `damage_reaction`, `fopAcM_createDisappear`, `fopAc_Delete`, `fopAc_Execute`, `frame_checkPass_027F2BF8`, `frame_update`, `pw_execute`

/* SPDX-License-Identifier: MPL-2.0   How loud and how high: everything the ear may want changed in Ophion's fight is here. */
#pragma once
#define MIX_MUSIC 1.0f        /* our music (1: as loud as the game's own boss tracks) */
#define MIX_OWN 0.6f          /* our own synthesized sounds (falling stars, the wave, ...) */
#define MIX_STARS 0.38f       /* of these the falling stars and their landing: 4 dB less, they were the loudest moments of the fight (+9 to +13 dB over the music) */
#define MIX_VOICE 1.0f        /* his voice, the game's sound: 1 as the game plays it */
#define VOICE_PITCH 0.75f     /* and its pitch: 1 is Molgera's, 0.75 a fourth lower */

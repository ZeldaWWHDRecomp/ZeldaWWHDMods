/* SPDX-License-Identifier: MPL-2.0
 * ophion_marks.h (direction A, boss-model/out): everything ophion.c knows about the model besides its clips' names and lengths. A new
 * model comes in by its GLB, its points table and this file. Frames at 30 a second, game units (1 m = 100). */
#pragma once
/* breach */
#define HEAD_UP0 24           /* the head can be hit from this frame */
#define HEAD_UP1 78           /* to this one */
#define B_SURFACE 12          /* he is up at the surface again by then */
#define B_THROUGH 22          /* he breaks through: column, roar */
#define B_FALL 80             /* he falls back: the second column */
#define B_UNDER 95            /* and is under: he hides again */
/* lunge */
#define REACH 420.0f          /* how far before Link the actor comes up (the pivot comes down 3.34 m before it, the bite 1.4 m further) */
#define L_WIND 15             /* he has risen, the wind-up begins */
#define L_LOCK 44             /* he no longer turns after Link */
#define L_STRIKE 60           /* the strike begins, the bite is out */
#define L_DOWN 68             /* the head is down; the bite goes in 4 frames later */
#define L_END 78              /* the last frame, hang's first pose */
/* frozen: how deep the actor is put, so that the gem is about 1 m over the water (R2: the lamps and the back show) */
#define FREEZE_SINK 100.0f
#define LAMP_SINK 90.0f
#define SLUMP_DAIS 455.0f     /* a freeze in the opening: he lies along the bank at these distances from the middle */
#define SLUMP_BANK 1095.0f
/* sweep */
#define S_SWING 52            /* the chains swing: they hurt */
#define S_CAUGHT 72           /* one is caught on the edge */
/* tailwave */
#define T_IMPACT 76           /* the tail strikes the water */
#define T_LEFT 340.0f         /* that far to his left */
/* frozen: the gem and the lamps in the actor's space */
static const s16 frozen_gem[3] = {19, 212, 39}, frozen_lamp[3][3] = {{45, 191, -349}, {195, 127, -576}, {434, 100, -766}};

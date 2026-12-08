/* SPDX-License-Identifier: MPL-2.0
 * isle_music.c: the sky island's music for base/isle (music helper). #include it in mod.c (after wwhd_guest.h and wwhd/bindings.h),
 * call isle_music_init() once (before any scene with a `music` step), and sky_music_area(n) once per logic step on the island's stages.
 * Needs sky_music.h, sky_music_tracks.h, rime_codec.h; the music itself is assets/sky_music.rmc (incbin past its header). */
#include "sky_music.h"
__asm__(".section .rodata.sky_music,\"a\",@progbits\n.balign 4\n.globl sky_music_data\nsky_music_data:\n.incbin \"../assets/sky_music.rmc\", 2772\n.previous\n");
static void isle_music_init(void) { sky_music_init(); }

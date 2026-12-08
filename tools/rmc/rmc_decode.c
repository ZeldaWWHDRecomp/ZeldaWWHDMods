/* SPDX-License-Identifier: MPL-2.0
 * rmc_decode.c: reference decoder of .rmc music assets, for reviewers: lists the tracks, or writes one as a 32 kHz stereo WAV.
 *   cc -O2 -o rmc_decode tools/rmc/rmc_decode.c
 *   ./rmc_decode music.rmc                      the tracks
 *   ./rmc_decode music.rmc <track> out.wav      one track, once through (a loop's seam is included at its end) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef int s32; typedef float f32;
#include "rmc.h"

static void put32(FILE* f, u32 v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24, f); }
static void put16(FILE* f, u32 v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }

int main(int argc, char** argv) {
    if (argc != 2 && argc != 4) { fprintf(stderr, "usage: rmc_decode file.rmc [track out.wav]\n"); return 2; }
    FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8* file = calloc(1, (size_t)n + 64);       /* the decoder may look up to 4 bytes past a track; the checker (rmc.py) refuses any such file */
    if (!file || fread(file, 1, (size_t)n, f) != (size_t)n) return 1;
    fclose(f);
    static rmc_pack pack;
    if (n < 1716 || rmc_load(&pack, file) < 0) { fprintf(stderr, "%s: not an .rmc file (check it with tools/rmc.py)\n", argv[1]); return 1; }
    if (argc == 2) {
        for (u32 t = 0; t < pack.tracks; ++t)
            printf("%.28s  %u frames%s\n", (const char*)rmc_entry(&pack, t), rmc_frames(&pack, t), rmc_loops(&pack, t) ? "  loop" : "");
        return 0;
    }
    s32 t = rmc_find(&pack, argv[2]); if (t < 0) { fprintf(stderr, "no track %s\n", argv[2]); return 1; }
    u32 frames = rmc_frames(&pack, (u32)t), loop = rmc_loops(&pack, (u32)t), count = loop ? frames : frames - 1;
    FILE* out = fopen(argv[3], "wb"); if (!out) { perror(argv[3]); return 1; }
    u32 bytes = count * RC_N * 4;
    fwrite("RIFF", 1, 4, out); put32(out, 36 + bytes); fwrite("WAVEfmt ", 1, 8, out); put32(out, 16); put16(out, 1); put16(out, 2);
    put32(out, 32000); put32(out, 32000 * 4); put16(out, 4); put16(out, 16); fwrite("data", 1, 4, out); put32(out, bytes);
    static rc_dec d; static f32 l[RC_N], r[RC_N];
    rmc_open(&d, &pack, (u32)t);
    if (!loop) rc_frame(&d, l, r);              /* the first frame's output is only the fade-in of its window */
    for (u32 i = 0; i < count; ++i) {
        rc_frame(&d, l, r);
        for (u32 k = 0; k < RC_N; ++k) {
            f32 a = l[k] * 32767.0f, b = r[k] * 32767.0f;
            s32 x = a > 32767 ? 32767 : a < -32768 ? -32768 : (s32)a, y = b > 32767 ? 32767 : b < -32768 ? -32768 : (s32)b;
            put16(out, (u32)x & 0xffff); put16(out, (u32)y & 0xffff);
        }
    }
    fclose(out);
    printf("%s: %s, %u frames, %.2f s\n", argv[3], argv[2], count, count * RC_N / 32000.0);
    return 0;
}

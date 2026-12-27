/* Native test: keys_opened_doors reads switch bits of a big-endian switch table. Prints the count per command line. */
#include <stdio.h>
#include "../src/keys.c"

int main(void) {
    unsigned char sw[16] = {0};
    int fails = 0;

    #define SET(n) sw[(n) / 32 * 4 + 3 - ((n) % 32) / 8] |= 1u << ((n) % 8)
    if (keys_opened_doors(0, sw) != 0) { puts("FAIL empty"); fails++; }
    SET(0x3C); SET(0x36);
    if (keys_opened_doors(0, sw) != 2) { puts("FAIL DRC two doors"); fails++; }
    if (keys_opened_doors(1, sw) != 0) { puts("FAIL other dungeon unaffected"); fails++; }
    SET(0x05); SET(0x4B); SET(0x1B); SET(0x7F);
    if (keys_opened_doors(1, sw) != 1 || keys_opened_doors(3, sw) != 1 || keys_opened_doors(4, sw) != 1) { puts("FAIL FW/ET/WT"); fails++; }
    if (keys_opened_doors(5, sw) != 0 || keys_opened_doors(-1, sw) != 0) { puts("FAIL range"); fails++; }
    SET(0x3D); SET(0x3E);
    if (keys_opened_doors(0, sw) != 4) { puts("FAIL DRC all"); fails++; }
    puts(fails ? "keys: FAILED" : "keys: all passed");
    return fails != 0;
}

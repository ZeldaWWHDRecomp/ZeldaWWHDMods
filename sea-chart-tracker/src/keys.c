#include "keys.h"

#define KEYS_MAX_DOORS 4

static const unsigned char key_door_switch[KEYS_DUNGEONS][KEYS_MAX_DOORS] = {
    { 0x3C, 0x3D, 0x36, 0x3E },  /* Dragon Roost Cavern: 4 key doors */
    { 0x05, 0xFF, 0xFF, 0xFF },  /* Forbidden Woods: 1 */
    { 0x1A, 0x0E, 0xFF, 0xFF },  /* Tower of the Gods: 2 */
    { 0x0F, 0x2F, 0x4B, 0xFF },  /* Earth Temple: 3 */
    { 0x13, 0x1B, 0xFF, 0xFF },  /* Wind Temple: 2 */
};

/* Switch n is bit n % 32 of the big-endian word n / 32. */
int keys_opened_doors(int dungeon, const volatile unsigned char* switch_bytes) {
    int opened = 0, i;

    if (dungeon < 0 || dungeon >= KEYS_DUNGEONS) {
        return 0;
    }
    for (i = 0; i < KEYS_MAX_DOORS; i++) {
        unsigned int n = key_door_switch[dungeon][i];

        if (n != 0xFF && ((switch_bytes[(n / 32) * 4 + 3 - (n % 32) / 8] >> (n % 8)) & 1u)) {
            opened++;
        }
    }
    return opened;
}

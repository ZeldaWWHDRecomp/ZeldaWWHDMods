/* Native test for src/permalink.c: prints what the decoder reads from the permalink in argv[1]. */
#include <stdio.h>
#include "wwhd_guest.h"
#include "../src/permalink.c"

int main(int argc, char** argv) {
    static Permalink p;
    unsigned int l, shown = 0;

    if (argc < 2 || !permalink_parse(argv[1], &p)) {
        puts("unreadable");
        return 0;
    }
    printf("version=%s seed=%s categories=%08x race=%d open_drc=%d skip=%d swords=%d magic=%d excluded=%u\n", p.version,
           p.seed, p.categories, p.dungeons_race_mode, p.open_drc, p.skip_refights, p.remove_swords,
           p.magic_always_double, p.excluded_count);
    for (l = 0; l < LG_LOCS; l++) {
        if (permalink_excluded(&p, l)) {
            printf("excluded: %s\n", lg_strings + lg_loc_name[l]);
            shown++;
        }
    }
    printf("matched=%u\n", shown);
    return 0;
}

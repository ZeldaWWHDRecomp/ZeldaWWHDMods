/* Native test harness for src/logic.c: reads item counts, prints "name<TAB>state" for every location.
 * Input per case: LG_TRACKED numbers (sure), then LG_TRACKED numbers (most). Items beyond LG_TRACKED are the
 * logic's unknown items: 0 sure, 99 most. A case with a negative first number ends the input. */
#include <stdio.h>
#include "../src/logic.c"

int main(void) {
    short sure[LG_ITEMS], most[LG_ITEMS];
    unsigned char state[LG_LOCS];
    int v, i;

    for (;;) {
        for (i = 0; i < LG_ITEMS; i++) {
            sure[i] = 0;
            most[i] = i < LG_TRACKED ? 0 : 99;
        }
        for (i = 0; i < LG_TRACKED; i++) {
            if (scanf("%d", &v) != 1 || v < 0) return 0;
            sure[i] = (short)v;
        }
        for (i = 0; i < LG_TRACKED; i++) {
            if (scanf("%d", &v) != 1) return 1;
            most[i] = (short)v;
        }
        logic_evaluate(sure, most, state);
        for (i = 0; i < LG_LOCS; i++) {
            printf("%s\t%d\n", logic_location_name(i), state[i]);
        }
        printf("--\n");
        fflush(stdout);
    }
}

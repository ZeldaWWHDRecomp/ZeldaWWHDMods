#include "tracker.h"
#include "checks.h"
#include "flag_watch.h"
#include "byte_rules.h"
#include "wwhd_guest.h"

/* Once per logic step: note new save flags, then work out which checks the held items open up
 * (cheap unless the items or the collected checks changed). */
void tracker_update(void) {
    flag_watch_update();
    byte_rules_update();
    checks_update();
}

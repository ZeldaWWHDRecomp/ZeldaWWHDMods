#ifndef AUTO_TRACKER_SALVAGE_TRACKER_H
#define AUTO_TRACKER_SALVAGE_TRACKER_H

/* Called when the game finishes salvaging a sunken treasure (daSalvage_c::end_salvage, `salvage` is the actor). */
void salvage_tracker_on_done(void* salvage);

#endif

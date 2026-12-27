#ifndef AUTO_TRACKER_PERMALINK_H
#define AUTO_TRACKER_PERMALINK_H

#include <stdbool.h>

/* The mod has no C library: a tiny string compare (equal = 0) and copy. */
static inline int pl_strcmp(const char* a, const char* b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}
static inline void pl_strcpy(char* dst, const char* src) {
    while ((*dst++ = *src++) != '\0') {
    }
}

/* The seed's settings, read out of the randomizer's permalink. */
typedef struct {
    char version[32];                 /* the randomizer release that made the permalink */
    char seed[48];                    /* the seed name */
    unsigned int categories;          /* LG_CAT_* bits the progression settings switch on (Always Progression included) */
    bool dungeons_race_mode;          /* Progress Dungeons = race mode: only the required dungeons hold checks */
    bool open_drc, skip_refights, remove_swords, magic_always_double;
    unsigned char excluded[45];       /* bit per location in the permalink's own order, set = excluded location */
    unsigned int excluded_count;
} Permalink;

/* Decodes the permalink text; false (and *out untouched) when it is not a permalink this build can read. */
bool permalink_parse(const char* text, Permalink* out);

/* True when the location with this logic index was excluded in the seed's settings. */
bool permalink_excluded(const Permalink* p, unsigned int logic_loc);

/* The seed the tracker is following: read from the game (randomizer.permalink) or typed in the mod's options. NULL
 * when there is none, and the mod's own options decide. Defined in checks.c. */
const Permalink* seed_settings(void);

#endif

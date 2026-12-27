#ifndef AUTO_TRACKER_ATLOG_H
#define AUTO_TRACKER_ATLOG_H

#include "wwhd_guest.h"

/*
 * Log lines of this mod. The port already starts every guest mod line with "[guestmod:auto-tracker]"; these add the
 * part of the tracker that wrote it, so a line reads "[guestmod:auto-tracker] [collect] ...":
 *   [setup]    checks.bin / collected.bin loading and what the table holds
 *   [chest]    a chest opened in the game that the table does not know
 *   [salvage]  a salvaged treasure that matches no check of the table
 *   [collect]  a check marked collected, and why
 *   [items]    an item learned from a collected chest
 *   [checks]   the logic result (counts), resets and new files
 */

#define AT_LOG_MAX 200

static unsigned int append_text_to_buffer(char* b, unsigned int n, const char* s) {
    while (*s && n < AT_LOG_MAX - 1) {
        b[n++] = *s++;
    }
    b[n] = '\0';
    return n;
}

static unsigned int append_int_to_buffer(char* b, unsigned int n, int v) {
    char t[12];
    unsigned int len = 0, u = v < 0 ? (unsigned int)-v : (unsigned int)v;

    if (v < 0) {
        n = append_text_to_buffer(b, n, "-");
    }
    do {
        t[len++] = (char)('0' + u % 10);
        u /= 10;
    } while (u && len < sizeof t);
    while (len && n < AT_LOG_MAX - 1) {
        b[n++] = t[--len];
    }
    b[n] = '\0';
    return n;
}

static unsigned int append_hex_to_buffer(char* b, unsigned int n, unsigned int v) {
    static const char digits[] = "0123456789ABCDEF";
    int i;

    n = append_text_to_buffer(b, n, "0x");
    for (i = 28; i >= 0 && n < AT_LOG_MAX - 1; i -= 4) {
        b[n++] = digits[(v >> i) & 15];
    }
    b[n] = '\0';
    return n;
}

/* A message made of up to three parts: text, then optionally a name or number, then more text. */
static void autotracker_log(const char* tag, const char* text) {
    char b[AT_LOG_MAX];
    unsigned int n = append_text_to_buffer(b, 0, "[");

    n = append_text_to_buffer(b, n, tag);
    n = append_text_to_buffer(b, n, "] ");
    append_text_to_buffer(b, n, text);
    wwhd_log(b);
}

static void autotracker_log_text(const char* tag, const char* text, const char* name, const char* tail) {
    char b[AT_LOG_MAX];
    unsigned int n = append_text_to_buffer(b, 0, "[");

    n = append_text_to_buffer(b, n, tag);
    n = append_text_to_buffer(b, n, "] ");
    n = append_text_to_buffer(b, n, text);
    n = append_text_to_buffer(b, n, name);
    append_text_to_buffer(b, n, tail);
    wwhd_log(b);
}

static void autotracker_log_int(const char* tag, const char* text, int v) {
    char b[AT_LOG_MAX];
    unsigned int n = append_text_to_buffer(b, 0, "[");

    n = append_text_to_buffer(b, n, tag);
    n = append_text_to_buffer(b, n, "] ");
    n = append_text_to_buffer(b, n, text);
    append_int_to_buffer(b, n, v);
    wwhd_log(b);
}

static void autotracker_log_hex(const char* tag, const char* text, unsigned int v) {
    char b[AT_LOG_MAX];
    unsigned int n = append_text_to_buffer(b, 0, "[");

    n = append_text_to_buffer(b, n, tag);
    n = append_text_to_buffer(b, n, "] ");
    n = append_text_to_buffer(b, n, text);
    append_hex_to_buffer(b, n, v);
    wwhd_log(b);
}

/* "<text><name> (<a>, <b>)" with two numbers, for chest and flag details. */
static void autotracker_log_check_with_values(const char* tag, const char* text, const char* name, const char* l1, int v1, const char* l2, int v2) {
    char b[AT_LOG_MAX];
    unsigned int n = append_text_to_buffer(b, 0, "[");

    n = append_text_to_buffer(b, n, tag);
    n = append_text_to_buffer(b, n, "] ");
    n = append_text_to_buffer(b, n, text);
    n = append_text_to_buffer(b, n, name);
    n = append_text_to_buffer(b, n, " (");
    n = append_text_to_buffer(b, n, l1);
    n = append_int_to_buffer(b, n, v1);
    n = append_text_to_buffer(b, n, ", ");
    n = append_text_to_buffer(b, n, l2);
    n = append_int_to_buffer(b, n, v2);
    append_text_to_buffer(b, n, ")");
    wwhd_log(b);
}

#endif

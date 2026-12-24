/* Internal: reading of an Arabic number, used by kana_convert. */
#ifndef KANA_NUM_H
#define KANA_NUM_H
#include "kana_c.h"

/* Receives one character of the reading; negative stops with that error. */
typedef int (*kana_put_t)(void *ctx, uint32_t cp);

/* As prev: directly after another number, so a hyphen is not a minus sign. */
#define KANA_AFTER_NUMBER 0xE000u

/* If a number starts at s, returns the bytes it covers including its counter,
 * and writes the reading to put (NULL to only measure). Returns 0 otherwise;
 * measure first, as part of a reading may have been written by then.
 * prev is the character before s, 0 at the start.
 * *counted tells whether a counter was included. When 0 is returned, *rc is
 * the length of a number to keep as text (the 32 of ESP32), or 0. */
#ifdef KANA_NO_NUMBERS
static inline size_t kana_number(const char *s, uint32_t prev, unsigned flags, int *counted,
                                 kana_put_t put, void *ctx, int *rc) {
    (void)s; (void)prev; (void)flags; (void)put; (void)ctx;
    *counted = 0; *rc = 0;
    return 0;
}
#else
size_t kana_number(const char *s, uint32_t prev, unsigned flags, int *counted,
                   kana_put_t put, void *ctx, int *rc);
#endif
#endif

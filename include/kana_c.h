#ifndef KANA_C_H
#define KANA_C_H
#include <stddef.h>
#include <stdint.h>
#include "jdict.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Define KANA_PROFILE_TINY=1 for short alerts on very small MCUs.
 * All translation units must use the same profile. */
#if defined(KANA_PROFILE_TINY) && KANA_PROFILE_TINY
#ifndef KANA_ARENA_BYTES
#define KANA_ARENA_BYTES 2048u
#endif
#ifndef KANA_MAX_SEGMENT
#define KANA_MAX_SEGMENT 128u
#endif
#endif

/* No heap allocations in the reader. Keep this in static storage or PSRAM.
 * Rebuild the library and clients with matching values if changed. */
#ifndef KANA_ARENA_BYTES
#define KANA_ARENA_BYTES 6144u
#endif
#ifndef KANA_MAX_SEGMENT
#define KANA_MAX_SEGMENT 384u
#endif
/* Encoded text. Japanese characters take 1 to 4 bytes here and 3 in UTF-8. */
#ifndef KANA_KEY_BYTES
#define KANA_KEY_BYTES ((KANA_MAX_SEGMENT * 4u + 2u) / 3u)
#endif
/* Longest reading of one word. The bundled dictionaries need 91 bytes. */
#ifndef KANA_READ_BYTES
#define KANA_READ_BYTES 128u
#endif
typedef struct {
    jdict_node_t arena[KANA_ARENA_BYTES / sizeof(jdict_node_t)];
    uint8_t key[KANA_KEY_BYTES];
    char reading[KANA_READ_BYTES];
} kana_workspace_t;

typedef struct {
    jdict_t dict;
    int ready;
} kana_reader_t;
enum {
    KANA_SPOKEN = 1u,         /* dictionary pronunciation rather than orthographic reading */
    KANA_GUESS_UNKNOWN = 2u,  /* optional single-character guessing; not guaranteed correct */
    KANA_EXPAND_LONG = 4u,    /* expand ー to the preceding kana vowel, where possible */
    KANA_KEEP_ASCII = 8u,     /* allow ASCII/fullwidth alphanumeric input for Koyori */
    KANA_NUMBERS = 16u,       /* read Arabic numbers, dates, times and counters */
#ifdef KANA_NO_NUMBERS        /* saves about 7 KB of code and tables */
    KANA_ALL_FLAGS = 15u
#else
    KANA_ALL_FLAGS = 31u
#endif
};
enum {
    KANA_OK = 0,
    KANA_UNCONVERTED = 1,     /* original non-kana retained */
    KANA_GUESSED = 2,         /* at least one guessed word */
    KANA_EARG = -1, KANA_EDICT = -2, KANA_EUTF8 = -3,
    KANA_ESEGMENT = -4, KANA_EANALYZE = -5, KANA_EOUTPUT = -6, KANA_EWORK = -7
};
/* blob must be trusted and remain readable for all calls, e.g. flash mmap.
 * No ownership transfer or copying. */
int kana_open(kana_reader_t *r, const void *blob, size_t bytes);
/* Input/output/workspace must not overlap. Output is NUL-terminated.
 * Negative result clears output. Nonnegative result is a bit mask.
 * ASCII whitespace and common punctuation delimit analysis segments and
 * are preserved. ー is retained unless KANA_EXPAND_LONG is set. Arabic numbers
 * stay as they are, reported as KANA_UNCONVERTED, unless KANA_NUMBERS is set. */
int kana_convert(const kana_reader_t *r, kana_workspace_t *work,
                 const char *utf8, char *out, size_t cap, unsigned flags);
/* Koyori-ready kana with native ASCII/fullwidth alphanumeric support.
 * Positive status means unresolved non-supported text or guessed reading;
 * call voice.say/prepare only for accepted status. */
int kana_koyori_prepare(const kana_reader_t *r,kana_workspace_t *work,
                        const char *utf8,char *out,size_t cap);
/* Speech backends limit the length of one utterance. Returns how many bytes
 * of converted text to speak next, at most max_bytes (at least 4; 0 only at
 * the end of the text): up to the first end of a sentence, else the last
 * pause or を, else the last mora that fits. Words are never judged. */
size_t kana_chunk(const char *kana, size_t max_bytes);
#ifdef __cplusplus
}
#endif
#endif

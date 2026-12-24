#ifndef KANA_C_H
#define KANA_C_H
#include <stddef.h>
#include <stdint.h>
#include "jdict.h"
#ifdef __cplusplus
extern "C" {
#endif

/* No heap allocations in the reader. Keep this in static storage or PSRAM.
 * Rebuild the library and clients with matching values if changed. */
#ifndef KANA_ARENA_BYTES
#define KANA_ARENA_BYTES (96u * 1024u)
#endif
#define KANA_MAX_SEGMENT 384u
#define KANA_MAX_TOKENS KANA_MAX_SEGMENT
typedef struct {
    uint32_t arena[(KANA_ARENA_BYTES + 3u) / 4u];
    uint8_t key[KANA_MAX_SEGMENT * 4u];
    jdict_token_t tokens[KANA_MAX_TOKENS];
    char surface[KANA_MAX_SEGMENT + 1u];
    char feature[4096];
} kana_workspace_t;

typedef struct {
    jdict_t dict;
    int ready;
} kana_reader_t;
enum {
    KANA_SPOKEN = 1u,         /* dictionary pronunciation rather than orthographic reading */
    KANA_GUESS_UNKNOWN = 2u,  /* optional single-character guessing; not guaranteed correct */
    KANA_EXPAND_LONG = 4u     /* expand ー to the preceding kana vowel, where possible */
};
enum {
    KANA_OK = 0,
    KANA_UNCONVERTED = 1,     /* original non-kana retained */
    KANA_GUESSED = 2,         /* at least one guessed word */
    KANA_EARG = -1, KANA_EDICT = -2, KANA_EUTF8 = -3,
    KANA_ESEGMENT = -4, KANA_EANALYZE = -5, KANA_EOUTPUT = -6
};
/* blob must be trusted and remain readable for all calls, e.g. flash mmap.
 * No ownership transfer or copying. */
int kana_open(kana_reader_t *r, const void *blob, size_t bytes);
/* Input/output/workspace must not overlap. Output is NUL-terminated.
 * Negative result clears output. Nonnegative result is a bit mask.
 * ASCII whitespace and common punctuation delimit analysis segments and
 * are preserved. ー is retained unless KANA_EXPAND_LONG is set. Numeric normalization is not implemented. */
int kana_convert(const kana_reader_t *r, kana_workspace_t *work,
                 const char *utf8, char *out, size_t cap, unsigned flags);
#ifdef __cplusplus
}
#endif
#endif

/* Speak Japanese text of any length with any speech engine. */
#ifndef KANA_SPEECH_H
#define KANA_SPEECH_H
#include "kana_c.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Says one piece of kana, NUL-terminated, and returns
 *   0                once it is spoken or queued,
 *   KANA_SAY_SHORTER if it is too long: called again with a shorter piece,
 *   anything else    to stop. */
typedef int (*kana_say_t)(void *ctx, const char *kana);
enum { KANA_SAY_SHORTER = 1 };

/* kana_speak only: the engine stopped or refused the text. */
enum { KANA_ESPEECH = -8 };

typedef struct {
    const kana_reader_t *reader;
    kana_workspace_t *work;
    char *buf;            /* readings; about 4 times the longest sentence */
    size_t cap;
    unsigned flags;       /* as for kana_convert */
    size_t max_piece;     /* bytes of kana to try first; 120 suits Koyori */
    kana_say_t say;
    void *ctx;
} kana_speech_t;

/* Converts text sentence by sentence and passes it on in pieces cut at pauses.
 * All of the text is converted first: nothing is said if a part of it cannot be
 * read. Returns 0 or KANA_GUESSED when everything was said, a status with
 * KANA_UNCONVERTED or a negative error otherwise. After those, buf holds the
 * reading of the sentence in question, or is empty. */
int kana_speak(const kana_speech_t *speech, const char *text);

/* Short English description of a status of this library. */
const char *kana_status_text(int status);

#ifdef __cplusplus
}
#endif
#endif

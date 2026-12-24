#include "kana_speech.h"
#include <string.h>

/* Bytes up to the end of the first sentence. A long one is cut after 、, which
 * separates analysis segments as well, so the reading stays the same. */
static size_t sentence(const char *s, size_t max) {
    static const char ends[][4] = {"。", "！", "？", "」", "』", "）"};
    size_t i = 0, pause = 0;
    int ended = 0;
    while (s[i]) {
        size_t n = 1;
        int end = s[i] == '!' || s[i] == '?' || s[i] == '\n', closing = s[i] == ')';
        for (unsigned k = 0; k < 6; k++)
            if (!strncmp(s + i, ends[k], 3)) { n = 3; if (k < 3) end = 1; else closing = 1; }
        if (ended && !end && !closing) return i;
        if (!strncmp(s + i, "、", 3)) { n = 3; pause = i + 3; }
        ended |= end;
        i += n;
        if (i > max && pause) return pause;
    }
    return i;
}

static int say(const kana_speech_t *v) {
    for (char *p = v->buf; *p;) {
        size_t limit = v->max_piece, n;
        int rc;
        do {
            if (limit < 4) return KANA_ESPEECH;
            n = kana_chunk(p, limit);
            char next = p[n];
            p[n] = 0;
            rc = v->say(v->ctx, p);
            p[n] = next;
            limit = n - n / 8 - 1;
        } while (rc == KANA_SAY_SHORTER);
        if (rc) return KANA_ESPEECH;
        p += n;
    }
    return 0;
}

int kana_speak(const kana_speech_t *v, const char *text) {
    int status = 0;
    if (!v || !text || !v->buf || v->cap < 8 || !v->say || v->max_piece < 4) return KANA_EARG;
    v->buf[0] = 0;
    /* One sentence needs no separate check. */
    for (int speaking = !text[sentence(text, v->cap / 4)]; speaking < 2; speaking++) {
        const char *p = text;
        while (*p) {
            /* The sentence waits at the end of buf while its reading grows from the start. */
            size_t n = sentence(p, v->cap / 4), room;
            int rc;
            if (n + 8 > v->cap) { v->buf[0] = 0; return KANA_EOUTPUT; }
            room = v->cap - n - 1;
            memcpy(v->buf + room, p, n);
            v->buf[v->cap - 1] = 0;
            rc = kana_convert(v->reader, v->work, v->buf + room, v->buf, room, v->flags);
            if (rc < 0 || (rc & KANA_UNCONVERTED)) return rc;
            status |= rc;
            if (speaking && (rc = say(v)) < 0) return rc;
            p += n;
        }
    }
    return status;
}

const char *kana_status_text(int status) {
    switch (status) {
    case KANA_OK: return "ok";
    case KANA_EARG: return "invalid argument, or the reader is not open";
    case KANA_EDICT: return "not a usable dictionary";
    case KANA_EUTF8: return "text is not valid UTF-8";
    case KANA_ESEGMENT: return "too long without punctuation";
    case KANA_EANALYZE: return "text cannot be analyzed";
    case KANA_EOUTPUT: return "output buffer too small";
    case KANA_EWORK: return "workspace too small for this text";
    case KANA_ESPEECH: return "speech stopped or refused";
    default: break;
    }
    if (status < 0) return "unknown error";
    return status & KANA_UNCONVERTED ? "contains characters without a reading" : "contains guessed readings";
}

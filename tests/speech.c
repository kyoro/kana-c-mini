/* kana_speak against kana_convert, with engines of different patience.
 * Usage: speech DICTIONARY CORPUS */
#include "kana_speech.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static kana_reader_t reader;
static kana_workspace_t work;
static int fails;
#define CHECK(x) do { if (!(x)) { fails++; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); } } while (0)

typedef struct { char said[65536]; size_t n; unsigned calls, stop_at; size_t most; } engine_t;
static engine_t engine;
static int say(void *ctx, const char *kana) {
    engine_t *e = ctx;
    size_t n = strlen(kana);
    if (!n) { CHECK(!"empty piece"); return -1; }
    if (n > e->most) return KANA_SAY_SHORTER;
    if (++e->calls == e->stop_at) return -1;
    memcpy(e->said + e->n, kana, n + 1);
    e->n += n;
    return 0;
}
static int speak(const char *text, size_t cap, size_t most, unsigned stop_at) {
    static char *buf;
    kana_speech_t s = {&reader, &work, NULL, cap, KANA_SPOKEN | KANA_KEEP_ASCII | KANA_NUMBERS, 120, say, &engine};
    int rc;
    free(buf);
    s.buf = buf = malloc(cap);      /* exact size, for the sanitizer */
    memset(&engine, 0, sizeof engine);
    engine.most = most; engine.stop_at = stop_at;
    rc = kana_speak(&s, text);
    CHECK(rc == KANA_EARG || memchr(buf, 0, cap));
    return rc;
}
static void *load(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    char *p;
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); rewind(f);
    p = malloc(*n + 1);
    if (!p || fread(p, 1, *n, f) != *n) exit(2);
    p[*n] = 0; fclose(f);
    return p;
}

int main(int argc, char **argv) {
    size_t n, lines = 0, compared = 0;
    static char whole[65536], text[8192];
    char *corpus, *line[256];
    if (argc != 3) return 2;
    void *dict = load(argv[1], &n);
    if (kana_open(&reader, dict, n)) return 2;
    corpus = load(argv[2], &n);
    for (char *p = strtok(corpus, "\n"); p && lines < 256; p = strtok(NULL, "\n")) line[lines++] = p;

    /* Whatever the engine accepts, it hears exactly the converted text. */
    srand(1);
    for (int round = 0; round < 1500; round++) {
        size_t most = 24 + (size_t)rand() % 120, cap = 1536;
        int rc, want;
        text[0] = 0;
        for (int k = rand() % 5 + 1; k; k--) {
            strcat(text, line[(size_t)rand() % lines]);
            strcat(text, rand() % 2 ? "\n" : "。");
        }
        want = kana_convert(&reader, &work, text, whole, sizeof whole, KANA_SPOKEN | KANA_KEEP_ASCII | KANA_NUMBERS);
        rc = speak(text, cap, most, 0);
        if (want == KANA_OK && rc == KANA_OK) { compared++; CHECK(!strcmp(engine.said, whole)); }
        else { CHECK(engine.calls == 0); CHECK(want != KANA_OK || rc == KANA_EOUTPUT); }
        speak(text, 8 + (size_t)rand() % 600, most, 0);      /* small buffers: no overrun */
    }
    CHECK(compared > 500);

    CHECK(speak("今日は良い天気です。", 512, 120, 0) == 0 && engine.calls == 1);
    CHECK(!strcmp(engine.said, "きょーわよいてんきです。"));
    CHECK(speak("はい。はい！」はい？", 512, 120, 0) == 0 && engine.calls == 3);
    /* Unreadable text anywhere: silence, and the sentence is reported. */
    CHECK(speak("今日は良い天気です。鿿です。", 512, 120, 0) == KANA_UNCONVERTED && engine.calls == 0);
    CHECK(speak("今日は良い天気です。\xff", 512, 120, 0) == KANA_EUTF8 && engine.calls == 0);
    CHECK(speak("はい。はい。はい。", 512, 120, 2) == KANA_ESPEECH && engine.calls == 2);
    CHECK(speak("はい。", 512, 2, 0) == KANA_ESPEECH && engine.calls == 0);
    CHECK(speak("", 512, 120, 0) == 0 && engine.calls == 0);
    CHECK(speak("今日は良い天気です。", 24, 120, 0) == KANA_EOUTPUT && engine.calls == 0);
    CHECK(speak("はい。", 4, 120, 0) == KANA_EARG);
    CHECK(kana_speak(NULL, "はい") == KANA_EARG);
    for (int s = -9; s <= 3; s++) CHECK(*kana_status_text(s));
    printf("kana_speak: %zu texts equal kana_convert, %d failures\n", compared, fails);
    return fails != 0;
}

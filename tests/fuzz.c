/* Mutation fuzzer for damaged dictionaries and arbitrary text. Build with
 * -fsanitize=address,undefined; any report is a failure. Deterministic.
 * Usage: fuzz DICT.krd ROUNDS SEED < corpus */
#include "kana_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t state;
static uint32_t rnd(uint32_t n) {
    state ^= state << 13; state ^= state >> 17; state ^= state << 5;
    return n ? state % n : 0;
}
static uint32_t get32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int main(int argc, char **argv) {
    static char line[256][400];
    unsigned lines = 0, opened = 0, converted = 0;
    if (argc != 4) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f || fseek(f, 0, SEEK_END)) return 2;
    size_t n = (size_t)ftell(f);
    uint8_t *blob = malloc(n);              /* exact size: overreads are caught */
    if (!blob || fseek(f, 0, SEEK_SET) || fread(blob, 1, n, f) != n) return 2;
    fclose(f);
    while (lines < 256 && fgets(line[lines], sizeof *line, stdin)) {
        line[lines][strcspn(line[lines], "\n")] = 0;
        lines++;
    }
    unsigned rounds = (unsigned)strtoul(argv[2], NULL, 0);
    unsigned sections = blob[6] | (unsigned)blob[7] << 8;
    state = (uint32_t)strtoul(argv[3], NULL, 0) * 2654435761u + 1u;
    kana_reader_t *r = malloc(sizeof *r);
    kana_workspace_t *w = malloc(sizeof *w);
    if (!r || !w || !lines) return 2;
    for (unsigned i = 0; i < rounds; i++) {
        struct { size_t at; uint8_t old; } undo[64];
        unsigned edits = rnd(4) ? 1 + rnd(4) : 1 + rnd(64);
        for (unsigned k = 0; k < edits; k++) {
            /* Pick a section first, so that small tables are hit as often. */
            const uint8_t *e = blob + 8 + 16u * rnd(sections);
            size_t off = get32(e + 8), len = get32(e + 12), at;
            if (rnd(16) == 0 || off >= n || !len) at = rnd(8 + 16 * sections);
            else at = off + rnd(rnd(3) || len < 32 ? (uint32_t)len : 32);
            if (at >= n) at = n - 1;
            undo[k].at = at; undo[k].old = blob[at];
            if (rnd(3)) blob[at] = (uint8_t)rnd(256);
            else blob[at] = (uint8_t)(rnd(2) ? 0xFF : blob[at] ^ (1u << rnd(8)));
        }
        size_t size = rnd(8) ? n : rnd((uint32_t)n + 1);
        uint8_t *shorter = NULL;
        const uint8_t *use = blob;
        if (size < n) {
            if (!(shorter = malloc(size + !size))) return 2;
            memcpy(shorter, blob, size); use = shorter;
        }
        if (kana_open(r, use, size) == KANA_OK) {
            opened++;
            for (int t = 0; t < 4; t++) {
                char text[400], out[600];
                strcpy(text, line[rnd(lines)]);
                size_t m = strlen(text);
                if (m && rnd(4) == 0) text[rnd((uint32_t)m)] = (char)rnd(256);
                size_t cap = rnd(4) ? sizeof out : 1 + rnd(64);
                int rc = kana_convert(r, w, text, out, cap, rnd(KANA_ALL_FLAGS + 1u));
                if (rc >= 0) converted++;
                if (strlen(out) >= cap || (rc < 0 && *out)) { puts("output contract broken"); return 1; }
            }
        }
        free(shorter);
        while (edits--) blob[undo[edits].at] = undo[edits].old;
    }
    printf("%u rounds: %u opened, %u conversions succeeded\n", rounds, opened, converted);
    free(r); free(w); free(blob);
    return 0;
}

/* Host side of run.py: same conversion, same "status<TAB>output" record. */
#include "kana_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static kana_reader_t reader;
static kana_workspace_t workspace;
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f || fseek(f, 0, SEEK_END)) return 2;
    long n = ftell(f);
    void *p = n > 0 ? malloc((size_t)n) : NULL;
    if (!p || fseek(f, 0, SEEK_SET) || fread(p, 1, (size_t)n, f) != (size_t)n) return 2;
    fclose(f);
    if (kana_open(&reader, p, (size_t)n)) return 2;
    char in[4096], out[8192];
    while (fgets(in, sizeof in, stdin)) {
        in[strcspn(in, "\n")] = 0;
        int rc = kana_convert(&reader, &workspace, in, out, sizeof out, (unsigned)strtoul(argv[2], NULL, 0));
        printf("%d\t%s\n", rc, out);
    }
    free(p);
    return 0;
}

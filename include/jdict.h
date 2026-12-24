/* K-1 辞書バイナリの読み出しと K-2 の Viterbi。
 *
 * 設計の決定は docs/decisions.md D-042〜D-044、実測は docs/measurements.md M-69〜M-77。
 * blob の形式は tools/pack_dict.py が作るもの（magic "KRD1"）。
 *
 * 規約（csrc の他のコアと同じ）:
 *   - 依存は libc の一部だけ。malloc をコアで呼ばない。作業領域は arena で渡す
 *   - blob は mmap した領域をそのまま指す（コピーしない）
 */
#ifndef JDICT_H
#define JDICT_H

#include <stddef.h>
#include <stdint.h>

#define JDICT_MAX_CATEGORIES 18   /* CharInfo.type is an 18-bit set */
#define JDICT_MAX_KEY      8191   /* keeps path costs inside int32 */

typedef struct {
    const uint8_t *blob;
    size_t         blob_len;

    const uint8_t *louds_bits;   /* LOUDS ビット列 */
    uint32_t       louds_bitlen;
    const uint8_t *labels;       /* ノードのラベル（1 B/node） */
    uint32_t       n_nodes;
    const uint8_t *term_bits;    /* 終端フラグ */
    const uint8_t *sel0;         /* select0 の標本（512 個ごと u32） */
    const uint8_t *surfck;       /* 見出し語 32 個ごとの累積エントリ数 u32 */

    const uint8_t *counts;       /* 見出し語ごとのエントリ数 */
    uint32_t       n_surfaces;

    const uint8_t *records;
    uint32_t n_entries;
    uint8_t class_bits, rec_width;
    const uint8_t *pool;
    uint32_t pool_len;
    const uint8_t *classes;      /* 4 B: lc u16, rc u16 */
    uint32_t n_classes;
    const uint8_t *kindex, *koff, *eoff, *moff;
    uint32_t n_kindex, n_koff, n_eoff, n_moff;

    const uint8_t *matrix;       /* 接続コスト（生 int16 LE）。flat[rc_prev + lsize*lc_cur] */
    uint16_t       lsize, rsize;

    /* 接続コストを**行ごとアフィン uint8** で持つ形（セクション `matrixa`。D-051 の ①）。
     * ⚠️ **`matrix` と排他。** どちらか一方だけが非 NULL になる。
     *    2 つの形式を 1 つのセクション名に入れないのは、`matrix` の長さ検査
     *    `len == 4 + 2*L*R` を厳密なまま残すため（M-100）。
     * 逆量子化は**整数で閉じる**（float を使うとホストと C で値が食い違う。C-060）:
     *     v = span ? lo[lc] + (q*span[lc]*2 + 255) / 510 : lo[lc]
     * 中間値は最大 255*17,342*2 = 8,844,420 で int32 に収まる。 */
    const uint8_t  *matrix_q;    /* q[rc_prev + lsize*lc_cur]（matrixa）
                                  * / q[cmap[rc_prev] + kc*rmap[lc_cur]]（matrixc） */
    const uint8_t  *matrix_lo;   /* lo[lc_cur]（matrixa） / lo[rmap[lc_cur]]（matrixc） */
    const uint8_t  *matrix_span; /* span も同様に索引する */

    /* 接続コストを**行・列クラスタ + 代表行列**で持つ形（セクション `matrixc`。M-106 §2）。
     * ⚠️ **`matrix` / `matrixa` と排他。** 3 つのうち 1 つだけが有効になる。
     * `matrix_rmap` が非 NULL なら matrixc で、`matrix_lo` / `matrix_span` / `matrix_q` は
     * **クラスタ番号で索引する**（行数 = kr、1 行の長さ = kc）。
     * 逆量子化の式は matrixa と同一（整数で閉じる。C-060）。 */
    const uint8_t *matrix_rmap;  /* lc_cur  → 行クラスタ。長さ rsize */
    const uint8_t *matrix_cmap;  /* rc_prev → 列クラスタ。長さ lsize */
    uint16_t        matrix_kr, matrix_kc;

    const uint8_t *keytab;       /* NUL 区切りの文字表（1 B 符号） */
    uint32_t       keytab_len;
    const uint8_t *keyesc;       /* 同・副表 */
    uint32_t       keyesc_len;
    uint8_t        fixed_keys;   /* 索引なしで両表とも 4 B 刻み */
    const uint8_t *moratab;      /* NUL 区切りのモーラ表（read / pron の復号） */
    uint32_t       moratab_len;
    const uint8_t *termck;       /* 512 ノードごとの累積終端数 u32 */
    uint32_t       n_termck;

    /* K-3: 未知語 */
    const uint8_t *char_names;   /* 32 B ずつのカテゴリ名 */
    uint32_t       n_char_cats;
    const uint8_t *char_info;    /* 65,535 件の CharInfo (u32)。`charr` のときは NULL */
    uint32_t       n_codepoints;

    /* 文字カテゴリを**レンジ表**で持つ形（セクション `charr`。M-106 §5）。
     * ⚠️ **`char` と排他**。65,535 符号位置は 106 run しかないので 262,496 B → 832 B。
     * ⚠️ **完全に無損失**（run に畳むだけ。ホストの往復で bit 一致を確認済み）。
     *     run[i] は 上位 20 bit = 開始符号位置 / 下位 12 bit = 値表の添字。
     *     開始位置の昇順なので二分探索で引く。 */
    const uint8_t *char_runs;    /* u32 × n_char_runs */
    uint32_t       n_char_runs;
    const uint8_t *char_vals;    /* u32 × distinct な CharInfo */
    uint32_t       n_char_vals;
    const uint8_t *unk;          /* 未知語エントリ（可変長） */
    uint32_t       unk_len;
    uint32_t       n_unk;
    /* カテゴリごとの unk の先頭（バイト位置と番号）と件数。 */
    uint16_t       unk_off[JDICT_MAX_CATEGORIES];
    uint8_t        unk_first[JDICT_MAX_CATEGORIES], unk_count[JDICT_MAX_CATEGORIES];
} jdict_t;

/* One lattice node, or list heads for eight key positions. */
typedef union {
    struct { uint32_t entry; int32_t cost; uint16_t end, col; int16_t prev, next; } v;
    int16_t head[8];
} jdict_node_t;

/* entry の最上位ビットが立っていたら **未知語**で、下位は unk エントリの番号。 */
#define JDICT_UNKNOWN_FLAG 0x80000000u

typedef struct { uint32_t entry; uint16_t begin, end; } jdict_token_t;

/* blob を開く。0 で成功、負でエラー。
 *
 * ⚠️ **`n` は「読んでよい上限」であって blob の長さではない。**
 *    端末は dict パーティション長を渡す（esp32/main/saan_dict.c）ので、
 *    実 blob より 125,776 B 大きい。成功したら `d->blob_len` に
 *    **セクション表から復元した実 extent** が入るので、そちらを使うこと。 */
int jdict_open(jdict_t *d, const uint8_t *blob, size_t n);

/* jdict_open の戻り値。⚠️ **-1 〜 -10 は既存の値**（変えると既存のログが別の意味になる）。 */
#define JDICT_ERR_MAGIC    (-1)
#define JDICT_ERR_VERSION  (-2)
/* -3 〜 -10 = 必須セクション（louds/counts/surfck/records/pool/classes/keytab/keyesc）が無い */
#define JDICT_ERR_MATRIX   (-11)  /* matrix / matrixa が無い / 長さが合わない / 寸法が 0 */
#define JDICT_ERR_SECTAB   (-12)  /* セクション表が壊れている（blob の外を指す等） */
#define JDICT_ERR_CHAR     (-13)  /* char セクションの長さが宣言と合わない */
#define JDICT_ERR_UNK      (-14)  /* unk セクションの長さが宣言と合わない */
#define JDICT_ERR_CKPT     (-15)  /* poolck / termck の長さが件数と合わない */

/* 文字列（UTF-8）を鍵バイト列に符号化する。out_n は入出力。0 で成功。 */
int jdict_encode_key(const jdict_t *d, const uint8_t *utf8, size_t n,
                  uint8_t *out, size_t *out_n);

/* 見出し語 rank のエントリ範囲。 */
void jdict_entry_range(const jdict_t *d, uint32_t rank,
                    uint32_t *first, uint32_t *count);

/* エントリの接続情報。 */
void jdict_entry_conn(const jdict_t *d, uint32_t entry,
                   uint16_t *lc, uint16_t *rc, int16_t *wcost);

/* 遷移コスト。⚠️ 索引は flat[rc_prev + lsize*lc_cur]（K-1 §9-3）。 */
int16_t jdict_trans(const jdict_t *d, uint16_t rc_prev, uint16_t lc_cur);

/* 符号位置 cp の CharInfo（生の u32）。表の外は 0 = DEFAULT / group=0 / invoke=0。
 * ビット割り当て: type:18 / default_type:8 / length:4 / group:1 / invoke:1。
 * ⚠️ **`char` と `charr` のどちらでも同じ値を返す**（charr_test.c がこれで突き合わせる）。 */
uint32_t jdict_char_raw(const jdict_t *d, uint32_t cp);

/* The character at key[p], p < key_n, and its encoded length. 0 if invalid. */
uint32_t jdict_key_char(const jdict_t *d, const uint8_t *key, size_t key_n,
                        size_t p, uint32_t *sym_bytes);
/* Dictionary reading (spoken=0) or pronunciation (1) as UTF-8 katakana.
 * Returns the byte count, or negative on invalid data or a small buffer. */
int jdict_entry_read(const jdict_t *d,uint32_t entry,int spoken,char *out,size_t out_n);
/* Lowest-cost entry whose surface is exactly this one character, or -1. */
int32_t jdict_guess_entry(const jdict_t *d, const uint8_t *key, size_t key_n);

/* Viterbi over key. arena is a 4-byte aligned array of jdict_node_t of arena_n
 * bytes. Returns the first node of the best path, to be walked with
 * jdict_next until it returns a negative number; -1 no path, -2 arena full. */
int jdict_search(const jdict_t *d, const uint8_t *key, size_t key_n,
                 void *arena, size_t arena_n);
int jdict_next(const void *arena, int node, jdict_token_t *out);

/* The same path as an array. Returns the token count, negative on error. */
int jdict_analyze(const jdict_t *d, const uint8_t *key, size_t key_n,
               void *arena, size_t arena_n, jdict_token_t *out, int max_out);

#endif

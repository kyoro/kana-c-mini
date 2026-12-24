/* K-1 辞書バイナリの読み出しと K-2 の Viterbi。詳細は jdict.h。
 *
 * ⚠️ 実装で必ず踏む落とし穴（K-1 §9-3 / §9-4。全部実際に踏んだ）:
 *   - 遷移コストの索引は flat[rc_prev + lsize*lc_cur]。
 *     MeCab 本家の式 (lcAttr + lsize*rcAttr) では**この辞書に合わない**（一致 0.91%）
 *   - LOUDS の子ノード番号は rank1(p) = p - (p より前の 0 の数)。1 ずれると
 *     落ちずに**全部 1 文字に分割される**
 *   - 位置ごとに 1 本だけ最良経路を残すのは Viterbi ではない。
 *     同じ位置で終わるノードでも rc が違えば後続コストが変わるので、
 *     **ノードごと**に最良の前任を持つ
 */
#include "jdict.h"
#include <string.h>

#define SELECT_STEP  512u
#define CHECKPOINT    32u
#define TERM_CHECKPOINT 512u
#define BOS_RC         0u
#define EOS_LC         0u
#define COST_INF   0x3FFFFFFF

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16)
           | ((uint32_t)p[3] << 24);
}
static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* KRD1: cost i16 + little-endian packed context / shared reading offset.
 * Compact records use 3..7 bytes; all candidates preserve source order. */
static void rec_unpack(const jdict_t *d,uint32_t entry,uint16_t *cid,
                       int16_t *cost,uint32_t *off) {
    const uint8_t *r=d->records+(size_t)entry*(2u+d->rec_width);
    uint32_t packed=0;
    for(unsigned i=0;i<d->rec_width && i<4u;i++) packed|=(uint32_t)r[2+i]<<(8u*i);
    if(cost)*cost=(int16_t)rd16(r);
    if(cid)*cid=(uint16_t)(packed&((1u<<d->class_bits)-1u));
    if(off) {
        *off=packed>>d->class_bits;
        if(d->rec_width==5u)*off|=(uint32_t)r[6]<<(32u-d->class_bits);
    }
}

/* 入力検査（M-100）。 */
#define JD_CHECK(cond, err)  do { if (!(cond)) return (err); } while (0)

/* ---------------------------------------------------------------- 区画 */

struct sec { const uint8_t *p; uint32_t len; };

static int find_sec(const uint8_t *blob, size_t n, const char *name, struct sec *out) {
    if (n < 8) return -1;
    uint16_t n_sec = rd16(blob + 6);
    for (uint16_t i = 0; i < n_sec; i++) {
        const uint8_t *e = blob + 8 + 16u * i;
        if ((size_t)(e - blob) + 16 > n) return -1;
        char nm[9]; memcpy(nm, e, 8); nm[8] = 0;
        if (strcmp(nm, name) == 0) {
            uint32_t off = rd32(e + 8), len = rd32(e + 12);
            /* ⚠️ **64 bit で足す。** ESP32 の size_t は 32 bit なので、
             *    off + len が巻き戻ると「blob の中」に見えてしまう。 */
            if ((uint64_t)off + len > (uint64_t)n) return -1;
            out->p = blob + off; out->len = len; return 0;
        }
    }
    return -1;
}

/* セクション表を**丸ごと**検査し、実 extent（= max(off+len)）を返す。
 *
 * ⚠️ **find_sec だけでは足りない。** あれは「引いたセクション」しか見ないので、
 *    引かないセクションが blob の外を指していても気づかない。
 * ⚠️ **`n` は上限であって長さではない**（端末はパーティション長を渡す）。
 *    ここで実 extent に絞り込むことで、焼き損ねた領域（0xFF）を読む窓を狭める。 */
static int scan_sectab(const uint8_t *blob, size_t n, size_t *end_out) {
    if (n < 8) return -1;
    uint16_t n_sec = rd16(blob + 6);
    if (n_sec == 0) return -1;
    uint64_t head = 8u + 16ull * n_sec;
    if (head > (uint64_t)n) return -1;
    uint64_t end = head;
    for (uint16_t i = 0; i < n_sec; i++) {
        const uint8_t *e = blob + 8 + 16u * i;
        uint32_t off = rd32(e + 8), len = rd32(e + 12);
        if ((uint64_t)off < head) return -1;            /* 表そのものに重なっている */
        if ((uint64_t)off + len > (uint64_t)n) return -1;
        if ((uint64_t)off + len > end) end = (uint64_t)off + len;
    }
    *end_out = (size_t)end;
    return 0;
}

static int unk_open(jdict_t *d);
static int fixed_table(const uint8_t *t, uint32_t len, int sorted);

int jdict_open(jdict_t *d, const uint8_t *blob, size_t n) {
    struct sec s;
    /* 相互検証に使うセクション長（フィールドを増やさずここで受ける）。 */
    uint32_t records_len = 0, surfck_len = 0, termck_len = 0;
    int unk_present = 0;
    memset(d, 0, sizeof *d);
    if (n < 8 || memcmp(blob, "KRD1", 4) != 0) return -1;
    /* KRD1 v1, compact reading dictionary. */
    uint16_t ver = rd16(blob + 4);
    if (ver != 1) return JDICT_ERR_VERSION;
    d->blob = blob;
    /* ⚠️ **セクション表を先に丸ごと検査する。** 通ったら blob_len は
     *    渡された n ではなく**実 extent**（M-100）。 */
    {
        size_t end = 0;
        if (scan_sectab(blob, n, &end) != 0) return JDICT_ERR_SECTAB;
        d->blob_len = end;
    }

    if (find_sec(blob, d->blob_len, "louds", &s) != 0) return -3;
    /* ⚠️ **ヘッダを読む前に長さを見る。** かつては `s.len` を一度も参照せず、
     *    宣言長 4 のセクションから 20 B のヘッダを読んでいた（jdict_open は 0 を返す）。 */
    JD_CHECK(s.len >= 20u, -3);
    d->louds_bitlen = rd32(s.p);
    d->n_nodes      = rd32(s.p + 4);
    uint32_t n_sup  = rd32(s.p + 8), n_blk = rd32(s.p + 12), n_sel = rd32(s.p + 16);
    /* 導出した末尾がセクションに収まるか。64 bit で足す（各項は uint32 で、和が溢れうる）。 */
    JD_CHECK(20ull + ((uint64_t)d->louds_bitlen + 7) / 8 + d->n_nodes
             + ((uint64_t)d->n_nodes + 7) / 8 + n_sup + n_blk + n_sel <= (uint64_t)s.len, -3);
    /* The rank tables of the upstream format are skipped: child numbers follow
     * from the position and the zero count, see louds_child(). */
    const uint8_t *q = s.p + 20;
    d->louds_bits = q; q += (d->louds_bitlen + 7) / 8;
    d->labels     = q; q += d->n_nodes;
    d->term_bits  = q; q += (d->n_nodes + 7) / 8;
    q += n_sup; q += n_blk;
    d->sel0       = q;
    JD_CHECK(d->n_nodes > 0u && d->n_nodes < 0x7FFFFFFFu && d->louds_bitlen < 0xFFFFFFE0u
             && n_sel / 4u >= (d->n_nodes - 1u) / SELECT_STEP + 1u, -3);
    if (find_sec(blob, d->blob_len, "counts", &s) != 0) return -4;
    d->counts = s.p; d->n_surfaces = s.len;
    if (find_sec(blob, d->blob_len, "surfck", &s) != 0) return -5;
    d->surfck = s.p; surfck_len = s.len;
    if(find_sec(blob,d->blob_len,"rmeta",&s)!=0 || s.len!=8)return -6;
    d->n_entries=rd32(s.p); d->class_bits=s.p[4];d->rec_width=s.p[5];
    JD_CHECK(d->n_entries>0 && d->class_bits>=1 && d->class_bits<=16 &&
             d->rec_width>=1 && d->rec_width<=5 && d->class_bits<8u*d->rec_width &&
             8u*d->rec_width-d->class_bits<=32u,-6);
    if(find_sec(blob,d->blob_len,"rrec",&s)!=0)return -6;
    d->records=s.p;records_len=s.len;
    if(find_sec(blob,d->blob_len,"rpool",&s)!=0 || !s.len)return -7;
    d->pool=s.p;d->pool_len=s.len;
    if(find_sec(blob,d->blob_len,"rclass",&s)!=0 || !s.len || s.len%4u)return -8;
    d->classes=s.p;d->n_classes=s.len/4u;
    JD_CHECK(d->n_classes<=(1u<<d->class_bits),-8);
    if (find_sec(blob, d->blob_len, "keytab", &s) != 0) return -9;
    d->keytab = s.p; d->keytab_len = s.len;
    if (find_sec(blob, d->blob_len, "keyesc", &s) != 0) return -10;
    d->keyesc = s.p; d->keyesc_len = s.len;
    if(find_sec(blob,d->blob_len,"moratab",&s)!=0 || !s.len)return -9;
    d->moratab=s.p;d->moratab_len=s.len;
    if(find_sec(blob,d->blob_len,"termck",&s)==0){d->termck=s.p;d->n_termck=s.len/4u;termck_len=s.len;}
    if(find_sec(blob,d->blob_len,"kindex",&s)==0){JD_CHECK(s.len%6u==0,-9);d->kindex=s.p;d->n_kindex=s.len/6u;}
    if(find_sec(blob,d->blob_len,"koff",&s)==0){JD_CHECK(s.len%2u==0,-9);d->koff=s.p;d->n_koff=s.len/2u;}
    if(find_sec(blob,d->blob_len,"eoff",&s)==0){JD_CHECK(s.len%2u==0,-9);d->eoff=s.p;d->n_eoff=s.len/2u;}
    if(find_sec(blob,d->blob_len,"moff",&s)==0){JD_CHECK(s.len%2u==0,-9);d->moff=s.p;d->n_moff=s.len/2u;}
    if (find_sec(blob, d->blob_len, "char", &s) == 0) {
        JD_CHECK(s.len >= 4u, -13);
        d->n_char_cats = rd32(s.p);
        /* ⚠️ char も同じ underflow を持っていた（n_codepoints が 1,073,741,823 になる）。 */
        JD_CHECK(4ull + 32ull * d->n_char_cats <= (uint64_t)s.len, -13);
        d->char_names  = s.p + 4;
        d->char_info   = s.p + 4 + 32u * d->n_char_cats;
        d->n_codepoints = (s.len - 4u - 32u * d->n_char_cats) / 4u;
    }
    if (find_sec(blob, d->blob_len, "charr", &s) == 0) {
        /* charr: ncat u32 / nrun u32 / 名前 32B×ncat / 値 u32×nval / run u32×nrun
         * ⚠️ **値表の長さは残りから逆算する**（形式に持たない）。M-106 §5 */
        JD_CHECK(s.len >= 8u, -13);
        uint32_t ncat = rd32(s.p), nrun = rd32(s.p + 4);
        JD_CHECK(nrun > 0u, -13);
        JD_CHECK(8ull + 32ull * ncat + 4ull * nrun <= (uint64_t)s.len, -13);
        d->n_char_cats = ncat;
        d->char_names  = s.p + 8;
        d->n_char_runs = nrun;
        d->char_vals   = s.p + 8 + 32u * ncat;
        d->char_runs   = s.p + s.len - 4u * nrun;
        d->n_char_vals = (uint32_t)((d->char_runs - d->char_vals) / 4);
        JD_CHECK(d->n_char_vals > 0u, -13);
        /* ⚠️ **値の添字が値表に収まるか、開始位置が昇順かを開き時に見る。**
         *    `char_raw` は範囲検査なしで引くので、1 bit 壊れると表の外を読む
         *    （matrixc の rmap / cmap と同じ形）。 */
        uint32_t prev_cp = 0;
        for (uint32_t i = 0; i < nrun; i++) {
            uint32_t r = rd32(d->char_runs + 4u * i);
            JD_CHECK((r & 0xFFFu) < d->n_char_vals, -13);
            JD_CHECK(i == 0 ? ((r >> 12) == 0u) : ((r >> 12) > prev_cp), -13);
            prev_cp = r >> 12;
        }
        d->n_codepoints = 65535u;
    }
    if (find_sec(blob, d->blob_len, "unk", &s) == 0) {
        /* ⚠️ 宣言長 0 だと unk_len が 0xFFFFFFFC になっていた。 */
        JD_CHECK(s.len >= 4u, -14);
        d->n_unk = rd32(s.p);
        d->unk = s.p + 4;
        d->unk_len = s.len - 4;
        unk_present = 1;
    }
    if(!d->kindex)d->fixed_keys=(uint8_t)(fixed_table(d->keytab,d->keytab_len,0) &&
                                          fixed_table(d->keyesc,d->keyesc_len,1));
    JD_CHECK(d->n_surfaces>0u,-4);
    JD_CHECK((uint64_t)d->n_entries*(2u+d->rec_width)==records_len,-6);
    {
        /* surfck / poolck / termck の長さが、それぞれの件数から計算した値と合うか */
        uint32_t want_surfck = 4u * ((d->n_surfaces + CHECKPOINT - 1u) / CHECKPOINT);
        JD_CHECK(surfck_len == want_surfck, -5);
        if (d->termck) {
            uint32_t want = 4u * ((d->n_nodes + TERM_CHECKPOINT - 1u) / TERM_CHECKPOINT);
            JD_CHECK(termck_len == want, -15);
        }
        /* records の件数が counts の合計と一致するか（O(32) で復元する） */
        uint32_t base = (d->n_surfaces - 1u) / CHECKPOINT;
        uint32_t tot = rd32(d->surfck + 4u * base);
        for (uint32_t j = base * CHECKPOINT; j < d->n_surfaces; j++) tot += d->counts[j];
        JD_CHECK(tot == d->n_entries, -6);
    }

    /* ⚠️ **matrix は必須。** かつては任意扱いで、無いと jdict_trans が
     *    `if (!d->matrix) return 0;` により**全遷移コスト 0 の Viterbi**を
     *    落ちも警告も無しに走らせていた（M-100 §2 で実測: セクション名を 1 バイト
     *    変えただけで held-out 300 文中 170 文の分割が変わり、警告は 1 つも出なかった。
     *    ⚠️ 少数文では取り方で 3/10 〜 7/10 と揺れる）。
     * ⚠️ **長さを厳密に見る。** かつては一切見ておらず、別形式のデータを int16 と
     *    して読み進めても境界検査に当たらなかった（M-100 §1: 10/10 文が 1 文字ずつに
     *    刻まれ、それでも jdict_open は 0 を返した）。 */
    /* ⚠️ **`matrix` / `matrixa` / `matrixc` はどれか 1 つ。2 つ以上あれば拒む。**
     *    黙って片方を選ぶと、焼き損ねた blob が「動くが読みだけ違う」形になる
     *    （M-100 で見た欠陥そのもの）。 */
    {
        struct sec sa, sc;
        const int has_i16 = (find_sec(blob, d->blob_len, "matrix",  &s)  == 0);
        const int has_aff = (find_sec(blob, d->blob_len, "matrixa", &sa) == 0);
        const int has_clu = (find_sec(blob, d->blob_len, "matrixc", &sc) == 0);
        /* ⚠️ **3 つのうち、ちょうど 1 つ。** 2 つ以上あると「動くが読みだけ違う」
         *    blob になる（M-100 で見た欠陥そのもの）。0 個は全遷移コスト 0 の Viterbi。 */
        if (has_i16 + has_aff + has_clu != 1) return JDICT_ERR_MATRIX;
        if (has_i16) {
            /* ⚠️ **rd16 より前に長さを見る。** find_sec は len == 0 のセクションを
             *    正常に返すので、matrix が blob の末尾にあると 4 B 越境してから拒んでいた
             *    （ASan で再現。M-100 §8）。 */
            JD_CHECK(s.len >= 4u, JDICT_ERR_MATRIX);
            uint32_t L = rd16(s.p), R = rd16(s.p + 2);
            if (L == 0 || R == 0) return JDICT_ERR_MATRIX;
            /* 64 bit で組む（2*65535*65535 は uint32 に入らない）。 */
            if ((uint64_t)s.len != 4ull + 2ull * L * R) return JDICT_ERR_MATRIX;
            d->lsize = (uint16_t)L; d->rsize = (uint16_t)R;
            d->matrix = s.p + 4;
        } else if (has_aff) {
            /* matrixa: lsize u16 / rsize u16 / bits u16 / reserved u16
             *          / lo i16[rsize] / span u16[rsize] / q u8[lsize*rsize] */
            JD_CHECK(sa.len >= 8u, JDICT_ERR_MATRIX);
            uint32_t L = rd16(sa.p), R = rd16(sa.p + 2), bits = rd16(sa.p + 4);
            if (L == 0 || R == 0) return JDICT_ERR_MATRIX;
            if (bits != 8u) return JDICT_ERR_MATRIX;       /* 未知の量子化幅 */
            if ((uint64_t)sa.len != 8ull + 4ull * R + (uint64_t)L * R)
                return JDICT_ERR_MATRIX;
            d->lsize = (uint16_t)L; d->rsize = (uint16_t)R;
            d->matrix_lo   = sa.p + 8;
            d->matrix_span = sa.p + 8 + 2u * R;
            d->matrix_q    = sa.p + 8u + 4u * R;
        } else {
            /* matrixc: lsize u16 / rsize u16 / bits u16 / kr u16 / kc u16 / reserved u16
             *          / lo i16[kr] / span u16[kr] / q u8[kr*kc]
             *          / rmap u16[rsize] / cmap u16[lsize]      （M-106 §2） */
            /* ⚠️ **rd16 より前に長さを見る。** matrixa と同じ理由（M-100 §8）。
             *    ⚠️ `if` で書く。`JD_CHECK` は WEAK ビルドで `((void)0)` になり、
             *    直後の宣言より前に文が来て C99 でコンパイルが通らない（1 回踏んだ）。 */
            if (sc.len < 12u) return JDICT_ERR_MATRIX;
            uint32_t L = rd16(sc.p), R = rd16(sc.p + 2), bits = rd16(sc.p + 4);
            uint32_t kr = rd16(sc.p + 6), kc = rd16(sc.p + 8);
            if (L == 0 || R == 0 || kr == 0 || kc == 0) return JDICT_ERR_MATRIX;
            if (bits != 8u) return JDICT_ERR_MATRIX;       /* 未知の量子化幅 */
            /* ⚠️ **クラスタ数が寸法を超えていないか。** 超えていると rmap / cmap が
             *    代表行列の外を指しうる（値だけでは気づけない）。 */
            if (kr > R || kc > L) return JDICT_ERR_MATRIX;
            if ((uint64_t)sc.len != 12ull + 4ull * kr + (uint64_t)kr * kc
                                    + 2ull * R + 2ull * L)
                return JDICT_ERR_MATRIX;
            d->lsize = (uint16_t)L; d->rsize = (uint16_t)R;
            d->matrix_kr = (uint16_t)kr; d->matrix_kc = (uint16_t)kc;
            d->matrix_lo   = sc.p + 12;
            d->matrix_span = sc.p + 12 + 2u * kr;
            d->matrix_q    = sc.p + 12u + 4u * kr;
            d->matrix_rmap = sc.p + 12u + 4u * kr + kr * kc;
            d->matrix_cmap = sc.p + 12u + 4u * kr + kr * kc + 2u * R;
            /* ⚠️ **写像の値域を開き時に見る。** `jdict_trans` は範囲検査なしで引くので、
             *    1 bit 壊れると代表行列の外を読む（matrixa の classes 検査と同じ形）。 */
            for (uint32_t i = 0; i < R; i++)
                JD_CHECK(rd16(d->matrix_rmap + 2u * i) < kr,
                         JDICT_ERR_MATRIX);
            for (uint32_t i = 0; i < L; i++)
                JD_CHECK(rd16(d->matrix_cmap + 2u * i) < kc,
                         JDICT_ERR_MATRIX);
        }
    }
    /* M-100 §8 の 4: エントリの lc / rc が行列の寸法に収まるか。
     * ⚠️ **誰も見ていなかった。** `jdict_trans` は `matrix[rc_prev + lsize*lc_cur]` を
     *    範囲検査なしで引くので、classes が 1 bit 壊れると行列の外を読む。
     * ⚠️ **classes は 5,299 件**（438,750 entries の実辞書）なので開き時 1 周は安い。 */
    for (uint32_t ci = 0; ci < d->n_classes; ci++) {
        const uint8_t *c = d->classes + 4u * ci;
        JD_CHECK(rd16(c) < d->rsize && rd16(c + 2) < d->lsize, JDICT_ERR_MATRIX);
    }
    if (unk_present && unk_open(d) != 0) return JDICT_ERR_UNK;
    return 0;
}

/* ---------------------------------------------------------------- 鍵 */

/* Without an index: are all characters 3 bytes, NUL-separated, so that entry
 * i is at 4*i? True for the 44k tables. `sorted` additionally asks for
 * ascending order, which allows binary search. */
static int fixed_table(const uint8_t *t, uint32_t len, int sorted) {
    if (len % 4u) return 0;
    for (uint32_t i = 0; i < len; i += 4u) {
        if (!t[i] || !t[i + 1u] || !t[i + 2u] || t[i + 3u]) return 0;
        if (sorted && i && memcmp(t + i - 4u, t + i, 3) >= 0) return 0;
    }
    return 1;
}

/* NUL 区切りの表から idx 番目の項目を探す。見つからなければ -1。 */
static int strtab_find(const uint8_t *tab, uint32_t len,
                       const uint8_t *item, uint32_t item_len) {
    uint32_t i = 0; int idx = 0;
    while (i < len) {
        uint32_t j = i;
        while (j < len && tab[j]) j++;
        if (j - i == item_len && memcmp(tab + i, item, item_len) == 0) return idx;
        idx++; i = j + 1;
    }
    return -1;
}

static uint32_t utf8_len(uint8_t c) {
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    return 4;
}

static uint32_t utf8_cp(const uint8_t *p, uint32_t n) {
    if (n == 1) return p[0];
    if (n == 2) return (uint32_t)((p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
    if (n == 3) return (uint32_t)((p[0] & 0x0F) << 12)
                     | (uint32_t)((p[1] & 0x3F) << 6) | (uint32_t)(p[2] & 0x3F);
    return (uint32_t)((p[0] & 0x07) << 18) | (uint32_t)((p[1] & 0x3F) << 12)
         | (uint32_t)((p[2] & 0x3F) << 6) | (uint32_t)(p[3] & 0x3F);
}

int jdict_encode_key(const jdict_t *d, const uint8_t *u, size_t n,
                  uint8_t *out, size_t *out_n) {
    size_t o = 0, i = 0;
    while (i < n) {
        uint32_t cl = utf8_len(u[i]);
        if (i + cl > n) return -1;
        int id=-1,e=-1;
        if(d->kindex){
            uint32_t cp=utf8_cp(u+i,cl),lo=0,hi=d->n_kindex;
            while(lo<hi){uint32_t m=lo+(hi-lo)/2u;if(rd32(d->kindex+6u*m)<cp)lo=m+1u;else hi=m;}
            if(lo<d->n_kindex && rd32(d->kindex+6u*lo)==cp){
                uint16_t tag=rd16(d->kindex+6u*lo+4u);
                if(tag&0x8000u)e=tag&0x7fffu;else id=tag;
            }
        }else if(d->fixed_keys){
            if(cl==3u){
                uint32_t lo=0,hi=d->keyesc_len/4u;
                while(lo<hi){uint32_t m=lo+(hi-lo)/2u;if(memcmp(d->keyesc+4u*m,u+i,3)<0)lo=m+1u;else hi=m;}
                if(4u*lo<d->keyesc_len && !memcmp(d->keyesc+4u*lo,u+i,3))e=(int)lo;
                else for(uint32_t k=0;k<d->keytab_len;k+=4u)
                    if(d->keytab[k+2u]==u[i+2u] && d->keytab[k+1u]==u[i+1u] && d->keytab[k]==u[i]){id=(int)(k/4u);break;}
            }
        }else id=strtab_find(d->keytab,d->keytab_len,u+i,cl);
        if (id >= 0xFE) return -1;
        if (id >= 0) {
            if (o + 1 > *out_n) return -2;
            out[o++] = (uint8_t)id;
        } else {
            if(!d->kindex && !d->fixed_keys)e=strtab_find(d->keyesc,d->keyesc_len,u+i,cl);
            if (e >= 0) {
                if (o + 3 > *out_n) return -2;
                out[o++] = 0xFF;
                out[o++] = (uint8_t)((e >> 8) & 0xFF);
                out[o++] = (uint8_t)(e & 0xFF);
            } else {
                uint32_t cp = utf8_cp(u + i, cl);
                if (o + 4 > *out_n) return -2;
                out[o++] = 0xFE;
                out[o++] = (uint8_t)((cp >> 16) & 0xFF);
                out[o++] = (uint8_t)((cp >> 8) & 0xFF);
                out[o++] = (uint8_t)(cp & 0xFF);
            }
        }
        i += cl;
    }
    *out_n = o;
    return 0;
}

/* ---------------------------------------------------------------- LOUDS */

static uint32_t bit_at(const uint8_t *b, uint32_t i) {
    return (uint32_t)((b[i >> 3] >> (i & 7)) & 1);
}

static uint32_t popcnt32(uint32_t v) {
    v -= (v >> 1) & 0x55555555u;
    v = (v & 0x33333333u) + ((v >> 2) & 0x33333333u);
    return (((v + (v >> 4)) & 0x0F0F0F0Fu) * 0x01010101u) >> 24;
}

/* Bits [i, i+32) of a bit string of `bits` bits, i a multiple of 8.
 * Positions past the end read as 0. */
static uint32_t bits32(const uint8_t *b, uint32_t bits, uint32_t i) {
    uint32_t bytes = (bits + 7u) / 8u, p = i >> 3;
    if (p + 4u <= bytes) return rd32(b + p);
    uint32_t v = 0;
    for (uint32_t k = 0; k < 4u && p + k < bytes; k++) v |= (uint32_t)b[p + k] << (8u * k);
    return v;
}

/* Position of the first 0 at or after pos; at most louds_bitlen. */
static uint32_t next0(const jdict_t *d, uint32_t pos) {
    while (pos < d->louds_bitlen) {
        uint32_t v = ~bits32(d->louds_bits, d->louds_bitlen, pos & ~7u) >> (pos & 7u);
        uint32_t left = 32u - (pos & 7u);
        if (!v) { pos += left; continue; }
        while (!(v & 0xFFu)) { v >>= 8; pos += 8u; }
        while (!(v & 1u)) { v >>= 1; pos++; }
        break;
    }
    return pos < d->louds_bitlen ? pos : d->louds_bitlen;
}

/* Position of the k-th (0-based) zero; louds_bitlen if there is none. */
static uint32_t select0(const jdict_t *d, uint32_t k) {
    uint32_t pos = rd32(d->sel0 + 4u * (k / SELECT_STEP));
    uint32_t need = k % SELECT_STEP;
    if (pos >= d->louds_bitlen) return d->louds_bitlen;
    /* The sample points at a zero. Count from its byte, including the zeros
     * that precede it there, then finish inside one 32-bit window. */
    uint32_t v = ~bits32(d->louds_bits, d->louds_bitlen, pos & ~7u);
    need += popcnt32(v & ((1u << (pos & 7u)) - 1u));
    pos &= ~7u;
    for (;;) {
        uint32_t c = popcnt32(v);
        if (c > need) break;
        need -= c; pos += 32u;
        if (pos >= d->louds_bitlen) return d->louds_bitlen;
        v = ~bits32(d->louds_bits, d->louds_bitlen, pos);
    }
    for (;;) {
        uint32_t c = popcnt32(v & 0xFFu);
        if (c > need) break;
        need -= c; pos += 8u; v >>= 8;
    }
    while (!(v & 1u) || need--) { v >>= 1; pos++; }
    return pos < d->louds_bitlen ? pos : d->louds_bitlen;
}

/* node の子のうちラベルが ch のもの。無ければ -1。
 * Children are the run of 1s after the node-th zero, so the first child's
 * number is its position minus the node+1 zeros before it: no rank table.
 * Sibling labels are sorted (the builder adds children in key order). */
static int32_t louds_child(const jdict_t *d, uint32_t node, uint8_t ch) {
    uint32_t p = select0(d, node) + 1u;
    if (p >= d->louds_bitlen || p <= node) return -1;
    uint32_t lo = p - (node + 1u), hi = lo + (next0(d, p) - p), end;
    if (hi > d->n_nodes) hi = d->n_nodes;
    end = hi;
    while (lo < hi) {
        uint32_t m = lo + (hi - lo) / 2u;
        if (d->labels[m] < ch) lo = m + 1u; else hi = m;
    }
    return lo < end && d->labels[lo] == ch ? (int32_t)lo : -1;
}

/* 前方宣言。実体は K-6 の節（索引を使う）。 */
static uint32_t term_rank_fast(const jdict_t *d, uint32_t node);
#define term_rank(d, node) term_rank_fast((d), (node))

/* Walk one key byte down the trie. Returns 0 if there is no such node. */
static int step(const jdict_t *d, uint32_t *node, uint8_t ch) {
    int32_t next = louds_child(d, *node, ch);
    if (next < 0) return 0;
    *node = (uint32_t)next;
    return 1;
}
/* Entries of the word that ends at this node; count 0 if none does. */
static uint32_t node_entries(const jdict_t *d, uint32_t node, uint32_t *count) {
    uint32_t first = 0, rank;
    *count = 0;
    if (bit_at(d->term_bits, node) && (rank = term_rank(d, node)) < d->n_surfaces)
        jdict_entry_range(d, rank, &first, count);
    return first;
}

/* ---------------------------------------------------------------- エントリ */

void jdict_entry_range(const jdict_t *d, uint32_t rank,
                    uint32_t *first, uint32_t *count) {
    uint32_t base = rank / CHECKPOINT;
    uint32_t off = rd32(d->surfck + 4u * base);
    for (uint32_t j = base * CHECKPOINT; j < rank; j++) off += d->counts[j];
    *first = off;
    *count = d->counts[rank];
    if (off > d->n_entries || *count > d->n_entries - off) *count = 0;
}

void jdict_entry_conn(const jdict_t *d,uint32_t entry,uint16_t *lc,uint16_t *rc,int16_t *wcost){
    uint16_t cid;rec_unpack(d,entry,&cid,wcost,NULL);
    if(cid>=d->n_classes){*lc=0;*rc=0;*wcost=32767;return;}
    *lc=rd16(d->classes+4u*cid);*rc=rd16(d->classes+4u*cid+2u);
}

/* ------------------------------------------------- K-6: 素性の復元 */

/* 前方宣言（実体は下の「未知語」節にある）。 */
static const uint8_t *strtab_at(const uint8_t *tab, uint32_t len, int idx,
                                uint32_t *out_len);
static uint32_t key_codepoint(const jdict_t *d, const uint8_t *key, size_t key_n,
                              size_t p, uint32_t *sym_bytes);

/* node より前の終端の数。⚠️ **索引が無いと O(n) 走査**（K-6 以前の実装）。 */
static uint32_t term_rank_fast(const jdict_t *d, uint32_t node) {
    uint32_t base = d->termck ? node / TERM_CHECKPOINT : 0;
    uint32_t r = d->termck ? rd32(d->termck + 4u * base) : 0;
    uint32_t i = base * TERM_CHECKPOINT;
    for (; i + 32u <= node; i += 32u) r += popcnt32(rd32(d->term_bits + (i >> 3)));
    if (i < node) r += popcnt32(bits32(d->term_bits, d->n_nodes, i) & ((1u << (node - i)) - 1u));
    return r;
}

uint32_t jdict_key_char(const jdict_t *d, const uint8_t *key, size_t key_n,
                        size_t p, uint32_t *sym_bytes) {
    return key_codepoint(d, key, key_n, p, sym_bytes);
}

/* NUL-terminated string table with optional Flash-only offsets. */
static const uint8_t *indexed_at(const uint8_t *table,uint32_t bytes,
    const uint8_t *offsets,uint32_t count,uint32_t id,uint32_t *len){
    if(!offsets)return strtab_at(table,bytes,(int)id,len);
    if(id>=count)return NULL;
    uint32_t o=rd16(offsets+2u*id);
    if(o>=bytes)return NULL;
    uint32_t j=o;while(j<bytes && table[j])j++;
    if(j==bytes)return NULL;
    *len=j-o;return table+o;
}
static int mora_decode(const jdict_t *d,const uint8_t *p,size_t n,char *out,size_t cap){
    if(!cap)return -1;
    size_t o=0;
    for(size_t i=0;i<n;i++){
        unsigned id=p[i];
        if(id==254u)continue; /* compound boundary, not a spoken character */
        if(id==255u){ /* upstream MoraCodec: FF, byte length, UTF-8 bytes */
            if(i+1u>=n)return -1;
            unsigned raw=p[++i];
            if(!raw || raw>n-i-1u || raw>=cap-o)return -1;
            memcpy(out+o,p+i+1u,raw);o+=raw;i+=raw;continue;
        }
        uint32_t ln=0;
        const uint8_t *m=indexed_at(d->moratab,d->moratab_len,d->moff,d->n_moff,id,&ln);
        if(!m || ln>=cap-o)return -1;
        memcpy(out+o,m,ln);o+=ln;
    }
    out[o]=0;return (int)o;
}
int jdict_entry_read(const jdict_t *d,uint32_t entry,int spoken,char *out,size_t cap){
    if(entry>=d->n_entries)return -1;
    uint32_t off;rec_unpack(d,entry,NULL,NULL,&off);
    if(off>d->pool_len || d->pool_len-off<2u)return -1;
    const uint8_t *p=d->pool+off;
    uint32_t pl=p[0],rl=p[1],rest=d->pool_len-off-2u;
    if(pl>rest || (rl!=255u && rl>rest-pl))return -1;
    if(spoken || rl==255u)return mora_decode(d,p+2,pl,out,cap);
    return mora_decode(d,p+2+pl,rl,out,cap);
}

/* The connection matrix as one resolved row (fixed left context), indexed by
 * matrix column. Contexts in one matrixc cluster have identical costs, so a
 * column number is all the search needs to keep per node.
 *
 * 行ごとアフィン uint8（`matrixa` / `matrixc`）は⚠️ **整数だけで閉じる。**
 * float スケールにするとホスト（float64）と C で値が食い違い、Viterbi の判断が
 * 変わりうる（M-99 §1 / C-060）。span == 0 の行は lo をそのまま返す。
 * 中間値は最大 255*17,342*2 = 8,844,420。int32 に収まる。 */
typedef struct { const uint8_t *cell; int32_t lo, span; } row_t;

static uint32_t matrix_row(const jdict_t *d, uint16_t lc) {
    return d->matrix_rmap ? rd16(d->matrix_rmap + 2u * lc) : lc;
}
static uint16_t matrix_col(const jdict_t *d, uint16_t rc) {
    return d->matrix_cmap ? rd16(d->matrix_cmap + 2u * rc) : rc;
}
static row_t row_open(const jdict_t *d, uint32_t row) {
    row_t r;
    if (d->matrix) {
        r.cell = d->matrix + 2u * (size_t)d->lsize * row; r.lo = r.span = 0;
    } else {
        r.cell = d->matrix_q + (size_t)(d->matrix_rmap ? d->matrix_kc : d->lsize) * row;
        r.lo = (int16_t)rd16(d->matrix_lo + 2u * row);
        r.span = rd16(d->matrix_span + 2u * row);
    }
    return r;
}
static int32_t row_cost(const jdict_t *d, const row_t *r, uint16_t col) {
    if (d->matrix) return (int16_t)rd16(r->cell + 2u * (size_t)col);
    return (int16_t)(r->lo + (r->span ? (r->cell[col] * r->span * 2 + 255) / 510 : 0));
}
int16_t jdict_trans(const jdict_t *d, uint16_t rc_prev, uint16_t lc_cur) {
    row_t r = row_open(d, matrix_row(d, lc_cur));
    return (int16_t)row_cost(d, &r, matrix_col(d, rc_prev));
}

/* ---------------------------------------------------------------- 未知語 */

#define MAX_GROUPING 24u          /* MeCab の MAX_GROUPING_SIZE */

static uint32_t char_raw(const jdict_t *d, uint32_t cp);
uint32_t jdict_char_raw(const jdict_t *d, uint32_t cp) { return char_raw(d, cp); }

static uint32_t char_raw(const jdict_t *d, uint32_t cp) {
    if (cp >= d->n_codepoints) return 0;                    /* 表の外は DEFAULT */
    if (d->char_info) return rd32(d->char_info + 4u * cp);
    if (!d->char_runs) return 0;
    /* レンジ表（`charr`）: 開始位置 <= cp の最後の run を二分探索で引く。
     * ⚠️ run[0] の開始位置は 0 と検査済みなので、必ず 1 つは見つかる。 */
    uint32_t lo = 0, hi = d->n_char_runs;                   /* [lo, hi) */
    while (hi - lo > 1u) {
        uint32_t mid = lo + (hi - lo) / 2u;
        if ((rd32(d->char_runs + 4u * mid) >> 12) <= cp) lo = mid; else hi = mid;
    }
    return rd32(d->char_vals + 4u * (rd32(d->char_runs + 4u * lo) & 0xFFFu));
}
static uint32_t ci_type(uint32_t v)    { return v & 0x3FFFFu; }
static uint32_t ci_default(uint32_t v) { return (v >> 18) & 0xFFu; }
static uint32_t ci_length(uint32_t v)  { return (v >> 26) & 0xFu; }
static uint32_t ci_group(uint32_t v)   { return (v >> 30) & 1u; }
static uint32_t ci_invoke(uint32_t v)  { return (v >> 31) & 1u; }

/* NUL 区切り表の idx 番目を返す（長さも返す）。 */
static const uint8_t *strtab_at(const uint8_t *tab, uint32_t len, int idx,
                                uint32_t *out_len) {
    uint32_t i = 0; int k = 0;
    while (i < len) {
        uint32_t j = i;
        while (j < len && tab[j]) j++;
        if (k == idx) { *out_len = j - i; return tab + i; }
        k++; i = j + 1;
    }
    *out_len = 0; return NULL;
}

/* 鍵バイト列の位置 p にある記号のコードポイントと、記号のバイト長。 */
static uint32_t key_codepoint(const jdict_t *d, const uint8_t *key, size_t key_n,
                              size_t p, uint32_t *sym_bytes) {
    uint8_t c = key[p];
    uint32_t n = 0, want = c == 0xFE ? 4u : c == 0xFF ? 3u : 1u;
    const uint8_t *u;
    if (want > key_n - p) { *sym_bytes = (uint32_t)(key_n - p); return 0; }
    *sym_bytes = want;
    if (d->fixed_keys && c != 0xFE) {
        uint32_t i = 4u * (c == 0xFF ? ((uint32_t)key[p+1] << 8) | key[p+2] : c);
        if (i >= (c == 0xFF ? d->keyesc_len : d->keytab_len)) return 0;
        return utf8_cp((c == 0xFF ? d->keyesc : d->keytab) + i, 3);
    }
    if (c == 0xFE)
        return ((uint32_t)key[p+1] << 16) | ((uint32_t)key[p+2] << 8) | key[p+3];
    if (c == 0xFF)
        u = indexed_at(d->keyesc, d->keyesc_len, d->eoff, d->n_eoff,
                       ((uint32_t)key[p+1] << 8) | key[p+2], &n);
    else
        u = indexed_at(d->keytab, d->keytab_len, d->koff, d->n_koff, c, &n);
    return u && n >= 1u && n <= 4u ? utf8_cp(u, n) : 0;
}

/* unk は「lc rc wcost カテゴリ名 NUL 素性 NUL」の並び。 */
static const uint8_t *unk_next(const jdict_t *d, const uint8_t *p, const uint8_t **cat) {
    const uint8_t *e = d->unk + d->unk_len;
    if ((size_t)(e - p) < 8u) return NULL;
    *cat = p += 6;
    for (int k = 0; k < 2; k++) {
        while (p < e && *p) p++;
        if (p == e) return NULL;
        p++;
    }
    return p;
}
/* Validate every entry once and remember where each category starts. */
static int unk_open(jdict_t *d) {
    const uint8_t *p = d->unk, *cat;
    if (d->n_char_cats > JDICT_MAX_CATEGORIES || d->unk_len > 0xFFFFu) return -1;
    for (uint32_t k = 0; k < d->n_unk; k++) {
        const uint8_t *entry = p;
        if (!(p = unk_next(d, p, &cat))) return -1;
        if (rd16(entry) >= d->rsize || rd16(entry + 2) >= d->lsize) return -1;
        for (uint32_t c = 0; c < d->n_char_cats; c++) {
            const uint8_t *name = d->char_names + 32u * c;
            uint32_t n = 0;
            while (n < 32u && name[n]) n++;
            if (strlen((const char *)cat) != n || memcmp(cat, name, n) != 0) continue;
            if (!d->unk_count[c]) {
                d->unk_off[c] = (uint16_t)(entry - d->unk);
                d->unk_first[c] = (uint8_t)k;
            }
            /* The table is grouped by category; reject anything else. */
            if (d->unk_first[c] + d->unk_count[c] != k || k > 255u) return -1;
            d->unk_count[c]++;
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- Viterbi */

/* The arena holds nodes from the front and one list head per key position,
 * eight to a slot, from the back.
 *
 * Every node ending at one position sees the same future through its matrix
 * column alone. So of the nodes with equal end and column only the cheapest
 * can be on a best path, and the others are not stored. Lists keep the
 * original enumeration order (newest first); on equal cost the search takes
 * the oldest, exactly like upstream. This is not beam pruning: the path is
 * the same one a full lattice gives.
 *
 * Once a position is expanded, its nodes are only needed as links of a path.
 * From then on `col` counts the nodes that point back to them, and nodes
 * nobody points to are recycled. */
typedef struct {
    const jdict_t *d;
    jdict_node_t *nodes;
    uint32_t cap, limit, n;        /* slots, slots usable for nodes, touched */
    int16_t free;                  /* recycled slots, linked through next */
    size_t at, last;               /* position being expanded, furthest end */
    int rescue;                    /* see jdict_search */
    /* Best predecessor by matrix row, valid for the current position only. */
    struct { int32_t cost; uint16_t row; int16_t prev; } memo[16];
} lattice_t;

static int16_t *head_at(lattice_t *t, size_t i) {
    return &t->nodes[t->cap - 1u - i / 8u].head[i % 8u];
}

/* Cheapest way to reach the current position with left-context row `row`. */
static int32_t best_prev(lattice_t *t, uint32_t row, int16_t *prev) {
    unsigned slot = row % 16u;
    if (t->memo[slot].prev != -2 && t->memo[slot].row == row) {
        *prev = t->memo[slot].prev;
        return t->memo[slot].cost;
    }
    row_t r = row_open(t->d, row);
    int32_t best = COST_INF; int16_t bp = -1;
    if (t->at == 0) best = row_cost(t->d, &r, matrix_col(t->d, BOS_RC));
    else for (int16_t k = *head_at(t, t->at); k >= 0; k = t->nodes[k].v.next) {
        int32_t c = t->nodes[k].v.cost + row_cost(t->d, &r, t->nodes[k].v.col);
        if (c <= best) { best = c; bp = k; }
    }
    t->memo[slot].row = (uint16_t)row;
    t->memo[slot].cost = best;
    t->memo[slot].prev = bp;
    *prev = bp;
    return best;
}

/* Drop one reference to node k, and whatever that leaves unreferenced. */
static void release(lattice_t *t, int16_t k) {
    while (k >= 0 && t->nodes[k].v.end < t->at && --t->nodes[k].v.col == 0) {
        int16_t prev = t->nodes[k].v.prev;
        t->nodes[k].v.next = t->free;
        t->free = k;
        k = prev;
    }
}

/* The current position is done: count references to its nodes, which come
 * from the newest nodes of the lists up to the furthest end, and recycle the rest. */
static void retire(lattice_t *t) {
    int16_t k, next;
    if (t->at == 0) return;
    for (k = *head_at(t, t->at); k >= 0; k = t->nodes[k].v.next) t->nodes[k].v.col = 1;
    for (size_t e = t->at + 1u; e <= t->last; e++)
        for (k = *head_at(t, e); k >= 0; k = t->nodes[k].v.next) {
            int16_t p = t->nodes[k].v.prev;
            if (p < 0 || t->nodes[p].v.end != t->at) break;
            t->nodes[p].v.col++;
        }
    k = *head_at(t, t->at);
    t->at++;                            /* now release() applies to them */
    for (; k >= 0; k = next) { next = t->nodes[k].v.next; release(t, k); }
}

static int add_node(lattice_t *t, uint32_t entry, size_t end,
                    uint16_t lc, uint16_t rc, int16_t wcost) {
    int16_t prev, k, *link;
    int32_t cost = best_prev(t, matrix_row(t->d, lc), &prev) + wcost;
    uint16_t col = matrix_col(t->d, rc);
    for (link = head_at(t, end); (k = *link) >= 0; link = &t->nodes[k].v.next) {
        if (t->nodes[k].v.col != col) continue;
        if (t->nodes[k].v.cost <= cost) return 0;
        *link = t->nodes[k].v.next;     /* superseded: reuse its slot */
        release(t, t->nodes[k].v.prev);
        break;
    }
    if (k < 0) {
        if (t->free >= 0) { k = t->free; t->free = t->nodes[k].v.next; }
        else if (t->n < t->limit) k = (int16_t)t->n++;
        else return -2;
    }
    if (end > t->last) t->last = end;
    link = head_at(t, end);
    t->nodes[k].v.entry = entry;
    t->nodes[k].v.cost = cost;
    t->nodes[k].v.end = (uint16_t)end;
    t->nodes[k].v.col = col;
    t->nodes[k].v.prev = prev;
    t->nodes[k].v.next = *link;
    *link = k;
    return 0;
}

/* 未知語ノード（K-3）。
 * MeCab の規則: 辞書に当たらなかったか、その文字カテゴリが invoke なら
 * 未知語ノードを作る。group なら同カテゴリの連なり（最大 24 文字）を
 * 1 ノードに、length があれば 1..length 文字のノードも作る。
 * ⚠️ wcost は unk.dic の値を**そのまま**使う（実測で確認。スケールしない）。
 * ⚠️ **同カテゴリの文字しか伸ばせない。** これを入れないと「たけーな」で
 *    `ー`(KATAKANA, length=2) が次の `な`(HIRAGANA) を巻き込んで 2 文字ノードに
 *    なり、MeCab と食い違う（実際に踏んだ）。 */
static int unknown_invoke(const jdict_t *d, const uint8_t *key, size_t key_n, size_t at) {
    uint32_t sb;
    return (int)ci_invoke(char_raw(d, key_codepoint(d, key, key_n, at, &sb)));
}
static int add_unknown(lattice_t *t, const uint8_t *key, size_t key_n) {
    const jdict_t *d = t->d;
    uint32_t sb, v0;
    v0 = char_raw(d, key_codepoint(d, key, key_n, t->at, &sb));
    uint32_t cat = ci_default(v0), group = ci_group(v0) ? MAX_GROUPING : 1u;
    uint32_t len = ci_length(v0), nch = 1;
    if (t->rescue && !len) len = 1;
    if (cat >= d->n_char_cats || !d->unk_count[cat]) return 0;
    size_t ends[16];                    /* ends[k]: end after k+1 characters */
    size_t p = t->at + sb, group_end = 0;
    ends[0] = p;
    while (p < key_n && nch < (group > len ? group : len)) {
        uint32_t cp = key_codepoint(d, key, key_n, p, &sb);
        if (!(ci_type(char_raw(d, cp)) & (1u << cat))) break;
        p += sb;
        if (nch < 16u) ends[nch] = p;
        nch++;
    }
    if (ci_group(v0)) group_end = p;
    /* The grouped node comes first, then 1..length without repeating it. */
    for (uint32_t k = ci_group(v0) ? 0u : 1u; k <= len; k++) {
        size_t end;
        if (k == 0) end = group_end;
        else {
            if (k > nch) break;
            end = ends[k - 1u];
            if (end == group_end) continue;
        }
        const uint8_t *e = d->unk + d->unk_off[cat], *name;
        for (uint32_t y = 0; y < d->unk_count[cat]; y++) {
            int rc = add_node(t, JDICT_UNKNOWN_FLAG | (d->unk_first[cat] + y), end,
                              rd16(e), rd16(e + 2), (int16_t)rd16(e + 4));
            if (rc) return rc;
            e = unk_next(d, e, &name);
        }
    }
    return 0;
}

static int search(const jdict_t *d, const uint8_t *key, size_t key_n,
                  void *arena, size_t arena_n, int rescue) {
    lattice_t t;
    if (!key_n || key_n > JDICT_MAX_KEY || ((uintptr_t)arena & 3u)) return -1;
    size_t slots = arena_n / sizeof(jdict_node_t), heads = key_n / 8u + 1u;
    if (slots > 32767u) slots = 32767u;
    if (slots < heads + 1u) return -2;
    t.d = d; t.nodes = (jdict_node_t *)arena; t.n = 0; t.free = -1; t.rescue = rescue; t.last = 0; t.cap = (uint32_t)slots; t.limit = (uint32_t)(slots - heads);
    for (size_t i = 0; i <= key_n; i++) *head_at(&t, i) = -1;

    for (size_t i = 0; i < key_n; i++) {
        /* この位置に到達できるか（BOS または既存ノードの終端） */
        if (i > 0 && *head_at(&t, i) < 0) continue;
        t.at = i;
        for (unsigned m = 0; m < 16u; m++) t.memo[m].prev = -2;
        /* Words first in source order after the unknown nodes. Unknown nodes
         * without "invoke" exist only if no word matches, so they can wait. */
        int invoke = unknown_invoke(d, key, key_n, i), words = 0, rc;
        if (invoke && (rc = add_unknown(&t, key, key_n)) != 0) return rc;
        uint32_t node = 0;
        for (size_t end = i; end < key_n && step(d, &node, key[end]); ) {
            uint32_t e, cnt;
            end++;
            for (e = node_entries(d, node, &cnt); cnt; cnt--, e++) {
                uint16_t lc, rcx; int16_t w;
                words = 1;
                jdict_entry_conn(d, e, &lc, &rcx, &w);
                if ((rc = add_node(&t, e, end, lc, rcx, w)) != 0) return rc;
            }
        }
        if (!invoke && !words && (rc = add_unknown(&t, key, key_n)) != 0) return rc;
        retire(&t);
    }

    /* EOS */
    if (*head_at(&t, key_n) < 0) return -1;
    t.at = key_n;
    for (unsigned m = 0; m < 16u; m++) t.memo[m].prev = -2;
    int16_t k, next = -1;
    best_prev(&t, matrix_row(d, EOS_LC), &k);
    /* Turn the back pointers around: v.next then leads from BOS to EOS. */
    while (k >= 0) {
        int16_t prev = t.nodes[k].v.prev;
        t.nodes[k].v.next = next;
        next = k; k = prev;
    }
    return next;
}

int jdict_search(const jdict_t *d, const uint8_t *key, size_t key_n,
                 void *arena, size_t arena_n) {
    int k = search(d, key, key_n, arena, arena_n, 0);
    /* Characters outside the category table (emoji, rare CJK) have no unknown
     * node upstream, which leaves the whole text without a path. Only then,
     * search again and let them pass as one-character unknown words. */
    return k == -1 ? search(d, key, key_n, arena, arena_n, 1) : k;
}

int jdict_next(const void *arena, int node, jdict_token_t *t) {
    const jdict_node_t *v = &((const jdict_node_t *)arena)[node];
    t->begin = v->v.prev < 0 ? 0 : ((const jdict_node_t *)arena)[v->v.prev].v.end;
    t->end = v->v.end;
    t->entry = v->v.entry;
    return v->v.next;
}

/* Optional unknown-word guess, equivalent to upstream single-character
 * lowest word cost heuristic. key[0..key_n) is one encoded character. */
int32_t jdict_guess_entry(const jdict_t *d, const uint8_t *key, size_t key_n) {
    int32_t best = -1; int16_t bw = 0;
    uint32_t node = 0, e, cnt;
    for (size_t i = 0; i < key_n; i++) if (!step(d, &node, key[i])) return -1;
    for (e = node_entries(d, node, &cnt); cnt; cnt--, e++) {
        uint16_t lc, rc; int16_t w;
        jdict_entry_conn(d, e, &lc, &rc, &w);
        if (best < 0 || w < bw) { best = (int32_t)e; bw = w; }
    }
    return best;
}

int jdict_analyze(const jdict_t *d, const uint8_t *key, size_t key_n, void *arena,
                  size_t arena_n, jdict_token_t *out, int max_out) {
    int k = jdict_search(d, key, key_n, arena, arena_n), n = 0;
    if (k < 0) return k;
    for (; k >= 0; n++) {
        if (n >= max_out) return -2;
        k = jdict_next(arena, k, &out[n]);
    }
    return n;
}

/* Readings of Arabic numbers with the counter that follows them.
 *
 * Everything is a chain of number words and one counter. How two neighbours
 * join (いち+ほん -> いっぽん) depends only on the last number word and the
 * class of what follows, so 百, 千 and 兆 go through the same rule as 本. */
#include "kana_num.h"
#include <string.h>
#ifndef KANA_NO_NUMBERS

/* In the tables, u and i are long vowels: う/い as written, ー as spoken. */
enum { W10 = 10, W100, W1000, WMAN, WOKU, WCHO, WREI, WNONE };
static const char words[][16] = {
    "ぜろ", "いち", "に", "さん", "よん", "ご", "ろく", "なな", "はち", "きゅu",
    "じゅu", "ひゃく", "せん", "まん", "おく", "ちょu", "れi"
};

enum {
    P,          /* no change */
    K,          /* いっ ろっ はっ じゅっ ひゃっ */
    KV,         /* K, and さんがい */
    S,          /* いっ はっ じゅっ */
    SV,         /* S, and さんぜん */
    HB,         /* いっぽん さんぼん よんほん */
    HP,         /* いっぷん さんぷん よんぷん */
    CLASS = 15,
    Y4 = 16,    /* よ */
    S7 = 32,    /* しち */
    K9 = 64,    /* く */
    N2 = 128    /* exactly 1 and 2: ひと, ふた */
};
typedef struct { const char *text, *read; uint8_t how; } counter_t;

/* A longer match wins, so exceptions are simply longer entries. A counter
 * without a reading is a word that must not be split; it stays as text. */
static const counter_t counters[] = {
    {"年", "ねん", P|Y4}, {"円", "えん", P|Y4}, {"人", "にん", P|Y4},
    {"人前", "にんまえ", P|Y4}, {"人称", "にんしょu", P}, {"時", "じ", P|Y4|S7|K9},
    {"時間", "じかん", P|Y4|S7|K9}, {"時計", 0, 0}, {"年度", "ねんど", P|Y4},
    {"年生", "ねんせi", P|Y4}, {"年代", "ねんだい", P|Y4},
    {"分", "ふん", HP}, {"分間", "ふんかん", HP}, {"分割", "ぶんかつ", P},
    {"秒", "びょu", P}, {"週", "しゅu", S}, {"週間", "しゅuかん", S},
    {"か月", "かげつ", K}, {"ヶ月", "かげつ", K}, {"カ月", "かげつ", K},
    {"ヵ月", "かげつ", K}, {"ケ月", "かげつ", K}, {"箇月", "かげつ", K},
    {"か所", "かしょ", K}, {"ヶ所", "かしょ", K}, {"カ所", "かしょ", K},
    {"箇所", "かしょ", K}, {"か国", "かこく", K}, {"カ国", "かこく", K},
    {"ヶ国", "かこく", K}, {"か国語", "かこくご", K}, {"カ国語", "かこくご", K},
    {"本", "ほん", HB}, {"本気", 0, 0}, {"匹", "ひき", HB}, {"杯", "はい", HB},
    {"票", "ひょu", HB}, {"泊", "はく", HP}, {"発", "はつ", HP}, {"歩", "ほ", HP},
    {"敗", "はい", HP}, {"個", "こ", K}, {"個人", 0, 0}, {"回", "かい", K},
    {"回転", "かいてん", K}, {"階", "かい", KV}, {"階建て", "かいだて", KV},
    {"軒", "けん", KV}, {"件", "けん", K}, {"巻", "かん", K}, {"曲", "きょく", K},
    {"期", "き", K}, {"級", "きゅu", K}, {"球", "きゅu", K}, {"局", "きょく", K},
    {"区", "く", K}, {"項", "こu", K}, {"戸", "こ", K}, {"勝", "しょu", S},
    {"歳", "さい", S}, {"才", "さい", S}, {"冊", "さつ", S}, {"足", "そく", SV},
    {"頭", "とu", S}, {"点", "てん", S}, {"丁目", "ちょuめ", S}, {"通", "つu", S},
    {"着", "ちゃく", S}, {"世紀", "せiき", S}, {"世帯", "せたい", S},
    {"種類", "しゅるい", S}, {"席", "せき", S}, {"隻", "せき", S}, {"社", "しゃ", S},
    {"章", "しょu", S}, {"節", "せつ", S}, {"色", "しょく", S}, {"室", "しつ", S},
    {"店舗", "てんぽ", S}, {"枚", "まい", P}, {"台", "だい", P}, {"台湾", 0, 0},
    {"度", "ど", P}, {"番", "ばん", P}, {"番地", "ばんち", P}, {"号", "ごu", P},
    {"号室", "ごuしつ", P}, {"号車", "ごuしゃ", P}, {"名", "めi", P},
    {"名様", "めiさま", P}, {"倍", "ばい", P}, {"位", "い", P}, {"羽", "わ", P},
    {"代", "だい", P}, {"話", "わ", P}, {"部", "ぶ", P}, {"問", "もん", P},
    {"文字", "もじ", P}, {"語", "ご", P}, {"字", "じ", P}, {"次", "じ", P},
    {"次元", "じげん", P}, {"条", "じょu", P}, {"行", "ぎょu", P}, {"列", "れつ", P},
    {"段", "だん", P}, {"畳", "じょu", P}, {"両", "りょu", P}, {"割", "わり", P},
    {"重", "じゅu", P}, {"角形", "かくけi", P}, {"番線", "ばんせん", P}, {"番目", "ばんめ", P},
    {"組", "くみ", P|N2}, {"箱", "はこ", P|N2}, {"袋", "ふくろ", P|N2},
    {"皿", "さら", P|N2}, {"部屋", "へや", P|N2}, {"晩", "ばん", P|N2},
    {"切れ", "きれ", P|N2}, {"粒", "つぶ", P|N2},
    {"キロ", "きろ", K}, {"キログラム", "きろぐらむ", K}, {"キロメートル", "きろめーとる", K},
    {"センチ", "せんち", S}, {"トン", "とん", S}, {"ページ", "ぺーじ", S},
    {"ポイント", "ぽいんと", S}, {"パーセント", "ぱーせんと", S},
    {"%", "ぱーせんと", S}, {"％", "ぱーせんと", S}, {"℃", "ど", P}, {"°C", "ど", P},
    {"°", "ど", P}, {"km", "きろめーとる", K}, {"cm", "せんちめーとる", S},
    {"mm", "みりめーとる", P}, {"m", "めーとる", P}, {"kg", "きろぐらむ", K},
    {"mg", "みりぐらむ", P}, {"g", "ぐらむ", P}, {"L", "りっとる", P},
    {"ml", "みりりっとる", P}, {"mL", "みりりっとる", P}, {"V", "ぼると", P},
    {"mV", "みりぼると", P}, {"A", "あんぺあ", P}, {"mA", "みりあんぺあ", P},
    {"W", "わっと", P}, {"kW", "きろわっと", K}, {"kWh", "きろわっとじ", K},
    {"Hz", "へるつ", P}, {"kHz", "きろへるつ", K}, {"MHz", "めがへるつ", P},
    {"GHz", "ぎがへるつ", P}, {"KB", "きろばいと", K}, {"kB", "きろばいと", K},
    {"MB", "めがばいと", P}, {"GB", "ぎがばいと", P}, {"TB", "てらばいと", P},
    {"ms", "みりびょu", P}, {"hPa", "へくとぱすかる", P}
};

typedef struct {
    kana_put_t put;
    void *ctx;
    int spoken, rc;
    int last;           /* number word not written yet, WNONE if none */
    unsigned shift;     /* change of its first kana */
} num_t;

static int is_letter(uint32_t c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= 0xff21 && c <= 0xff3a) || (c >= 0xff41 && c <= 0xff5a);
}
static int starts(const char *s, const char *prefix) {
    while (*prefix) if (*s++ != *prefix++) return 0;
    return 1;
}
/* One ASCII or fullwidth digit: its byte length and value, or 0. */
static size_t digit_at(const char *s, unsigned *value) {
    const unsigned char *p = (const unsigned char *)s;
    if (*p >= '0' && *p <= '9') { *value = *p - '0'; return 1; }
    if (p[0] == 0xef && p[1] == 0xbc && p[2] >= 0x90 && p[2] <= 0x99) {
        *value = p[2] - 0x90u; return 3;
    }
    return 0;
}
/* A punctuation mark in ASCII or fullwidth form: its byte length, or 0. */
static size_t mark_at(const char *s, char mark) {
    const unsigned char *p = (const unsigned char *)s;
    if (*s == mark) return 1;
    return p[0] == 0xef && p[1] == 0xbc && p[2] == 0x60 + (unsigned char)mark ? 3 : 0;
}
static size_t digits_at(const char *s, unsigned *count, uint64_t *value) {
    size_t n = 0, k; unsigned d;
    *count = 0; *value = 0;
    while ((k = digit_at(s + n, &d)) != 0) {
        if (*count < 17u) *value = *value * 10u + d;
        n += k; ++*count;
    }
    return n;
}

/* Write table text. The first kana moves by `shift`: は ば ぱ are neighbours. */
static void write_kana(num_t *n, const char *s, unsigned shift, size_t len) {
    const char *end = s + len;
    while (s < end && *s && n->rc == 0) {
        uint32_t c;
        if (*s == 'u' || *s == 'i') {
            c = n->spoken ? 0x30fcu : *s == 'u' ? 0x3046u : 0x3044u;
            s++;
        } else {
            c = ((uint32_t)(s[0] & 15) << 12 | (uint32_t)(s[1] & 63) << 6 | (uint32_t)(s[2] & 63)) + shift;
            s += 3; shift = 0;
        }
        if (n->put) n->rc = n->put(n->ctx, c);
    }
}

/* Write the pending number word in the form it takes before a word of class
 * `how`. Returns the shift for the first kana of that word. */
static unsigned join(num_t *n, unsigned how) {
    int w = n->last;
    unsigned cls = how & CLASS;
    if (w == WNONE) return 0;
    n->last = WNONE;
    if (w == 4 && (how & Y4)) { write_kana(n, "よ", 0, 3); return 0; }
    if (w == 7 && (how & S7)) { write_kana(n, "しち", 0, 6); return 0; }
    if (w == 9 && (how & K9)) { write_kana(n, "く", 0, 3); return 0; }
    int h = cls == HB || cls == HP;
    int small = cls != P && (w == 1 || w == 8 || w == W10 ||
                             ((w == 6 || w == W100) && (cls == K || cls == KV || h)));
    if (small) {
        /* Everything but the last kana, then っ. */
        write_kana(n, words[w], n->shift, w == W10 || w == W100 ? 6 : 3);
        write_kana(n, "っ", 0, 3);
        return h ? 2u : 0u;
    }
    write_kana(n, words[w], n->shift, sizeof words[w]);
    if (w == 3) return cls == HP ? 2u : cls == HB || cls == KV || cls == SV;
    if (w == W1000 || w == WMAN) return cls == HP ? 2u : cls == HB;
    return w == 4 && cls == HP ? 2u : 0u;
}
static void push(num_t *n, int word) {
    unsigned how = word == W100 ? HB : word == W1000 ? SV : word == WCHO ? S : P;
    unsigned shift = join(n, how);
    n->last = word; n->shift = shift;
}
static void push_text(num_t *n, const char *read, unsigned how) {
    unsigned shift = join(n, how);
    write_kana(n, read, shift, strlen(read));
}

static void push_digits(num_t *n, const char *s, size_t len) {
    unsigned d;
    for (size_t i = 0; i < len; ) {
        size_t k = digit_at(s + i, &d);
        if (k) push(n, (int)d);
        i += k ? k : 1;
    }
}
static void push_integer(num_t *n, uint64_t v) {
    static const int unit[] = {WCHO, WOKU, WMAN, WNONE};
    uint64_t scale = 1000000000000u;
    if (!v) push(n, 0);
    for (int g = 0; g < 4; g++, scale /= 10000u) {
        unsigned part = (unsigned)(v / scale % 10000u), place = 1000;
        for (int w = W1000; w >= W10; w--, place /= 10) {
            unsigned d = part / place % 10;
            if (d > 1 || (part == 1000 && place == 1000 && g < 3)) push(n, (int)d);
            if (d) push(n, w);
        }
        if (part % 10) push(n, (int)(part % 10));
        if (part && unit[g] != WNONE) push(n, unit[g]);
    }
}

static const counter_t *counter_at(const char *s, size_t *len) {
    const counter_t *best = NULL;
    *len = 0;
    for (size_t i = 0; i < sizeof counters / sizeof *counters; i++) {
        size_t n = strlen(counters[i].text);
        if (n <= *len || !starts(s, counters[i].text)) continue;
        /* "5m" but not "5min" */
        if ((unsigned char)counters[i].text[n - 1] < 128 && is_letter((unsigned char)counters[i].text[n - 1]) &&
            (is_letter((unsigned char)s[n]) || (s[n] >= '0' && s[n] <= '9'))) continue;
        best = &counters[i]; *len = n;
    }
    return best;
}
/* Days and つ have their own words for small numbers. */
static const char *native_day(uint64_t v, int after_month) {
    static const char days[][16] = {"ふつか", "みっか", "よっか", "いつか", "むいか",
                                    "なのか", "よuか", "ここのか", "とおか"};
    if (v == 1) return after_month ? "ついたち" : 0;
    if (v >= 2 && v <= 10) return days[v - 2];
    return v == 14 ? "じゅuよっか" : v == 20 ? "はつか" : v == 24 ? "にじゅuよっか" : 0;
}
static const char *native_count(uint64_t v) {
    static const char counts[][16] = {"ひとつ", "ふたつ", "みっつ", "よっつ", "いつつ",
                                      "むっつ", "ななつ", "やっつ", "ここのつ"};
    return v >= 1 && v <= 9 ? counts[v - 1] : 0;
}
static void push_month(num_t *n, uint64_t v) {
    if (v == 4) push_text(n, "し", P); else push_integer(n, v);
    push_text(n, "がつ", P|S7|K9);
}
static void push_day(num_t *n, uint64_t v, int after_month) {
    const char *day = native_day(v, after_month);
    if (day) push_text(n, day, P);
    else { push_integer(n, v); push_text(n, "にち", P|S7|K9); }
}

/* 2026/12/24, 2026-12-24 */
static size_t date_at(num_t *n, const char *s, unsigned count, uint64_t year, size_t len) {
    unsigned c1, c2; uint64_t month, day;
    size_t sep, a, b;
    char mark = mark_at(s + len, '/') ? '/' : '-';
    if (count != 4 || !(sep = mark_at(s + len, mark))) return 0;
    a = digits_at(s + len + sep, &c1, &month);
    if (c1 < 1 || c1 > 2 || month < 1 || month > 12) return 0;
    len += sep + a;
    if (!(sep = mark_at(s + len, mark))) return 0;
    b = digits_at(s + len + sep, &c2, &day);
    if (c2 < 1 || c2 > 2 || day < 1 || day > 31) return 0;
    push_integer(n, year); push_text(n, "ねん", P|Y4);
    push_month(n, month); push_day(n, day, 1);
    return len + sep + b;
}
/* 7:30, 19:05:20 */
static size_t time_at(num_t *n, const char *s, unsigned count, uint64_t hour, size_t len) {
    unsigned c1, c2 = 0; uint64_t minute, second = 0;
    size_t sep = mark_at(s + len, ':');
    if (!sep || count > 2 || hour > 24) return 0;
    len += sep + digits_at(s + len + sep, &c1, &minute);
    if (c1 != 2 || minute > 59) return 0;
    if ((sep = mark_at(s + len, ':')) != 0) {
        len += sep + digits_at(s + len + sep, &c2, &second);
        if (c2 != 2 || second > 59) return 0;
    }
    if (hour) push_integer(n, hour); else push(n, WREI);
    push_text(n, "じ", P|Y4|S7|K9);
    if (minute || second) { push_integer(n, minute); push_text(n, "ふん", HP); }
    if (second) { push_integer(n, second); push_text(n, "びょu", P); }
    return len;
}

size_t kana_number(const char *s, uint32_t prev, unsigned flags, int *counted,
                   kana_put_t put, void *ctx, int *rc) {
    num_t n = {put, ctx, (flags & KANA_SPOKEN) != 0, 0, WNONE, 0};
    unsigned count, d;
    uint64_t v;
    size_t len, k, at = 0;
    int exact = 1;
    *counted = 0; *rc = 0;
    if (prev >= '0' && prev <= '9') return 0;

    /* A sign, unless it could be a hyphen or a range. */
    if (*s == '-' || starts(s, "−") || starts(s, "－")) {
        k = *s == '-' ? 1 : 3;
        if (prev == ')' || prev == KANA_AFTER_NUMBER || is_letter(prev)) return 0;
        if (!digit_at(s + k, &d)) return 0;
        push_text(&n, "まいなす", P);
        at = k;
    }
    k = digits_at(s + at, &count, &v);
    if (!count) return 0;
    len = at + k;

    /* Part of a name such as ESP32: leave it to a backend that reads Latin. */
    if (is_letter(prev) && (flags & KANA_KEEP_ASCII)) {
        while ((k = mark_at(s + len, '.')) != 0 && digit_at(s + len + k, &d))
            len += k + digits_at(s + len + k, &count, &v);
        *rc = (int)len;
        return 0;
    }
    if ((k = date_at(&n, s, count, v, len)) != 0 || (k = time_at(&n, s, count, v, len)) != 0) {
        *counted = 1; *rc = n.rc; return k;
    }

    if (count > 16 || (count > 1 && digit_at(s + at, &d) && d == 0)) {
        /* Phone numbers, codes: digit by digit, a pause at each hyphen. */
        push_digits(&n, s + at, len - at);
        while ((k = mark_at(s + len, '-')) != 0 && digit_at(s + len + k, &d)) {
            size_t m = digits_at(s + len + k, &count, &v);
            join(&n, P);
            if (n.put && !n.rc) n.rc = n.put(n.ctx, 0x3001);
            push_digits(&n, s + len + k, m);
            len += k + m;
        }
        exact = 0;
    } else {
        /* 1,234,567 */
        if (count <= 3) for (;;) {
            unsigned c3; uint64_t part;
            if (!(k = mark_at(s + len, ','))) break;
            k += digits_at(s + len + k, &c3, &part);
            if (c3 != 3 || v >= 10000000000000u) break;
            v = v * 1000u + part; len += k;
        }
        if ((k = mark_at(s + len, '.')) != 0 && digit_at(s + len + k, &d)) {
            if (v) push_integer(&n, v); else push(&n, WREI);
            while ((k = mark_at(s + len, '.')) != 0 && digit_at(s + len + k, &d)) {
                size_t m = digits_at(s + len + k, &count, &v);
                push_text(&n, "てん", S);
                push_digits(&n, s + len + k, m);
                len += k + m;
            }
            exact = 0;
        } else if (!v && (starts(s + len, "時") || starts(s + len, "分") || starts(s + len, "度") ||
                          starts(s + len, "点") || starts(s + len, "℃"))) push(&n, WREI);
        else {
            const char *t = s + len;
            const char *own = 0;
            /* Counts with words of their own. */
            if (starts(t, "日中") && !starts(t, "日中に") && v == 1) {
                push_text(&n, "いちにちじゅu", P);
                *counted = 1; *rc = n.rc; return len + 6;
            }
            if (starts(t, "日") && !starts(t, "日本") && v <= 31) {
                push_day(&n, v, prev == 0x6708);
                *counted = 1; *rc = n.rc; return len + 3;
            }
            if (starts(t, "月") && v >= 1 && v <= 12) {
                push_month(&n, v);
                *counted = 1; *rc = n.rc; return len + 3;
            }
            if (starts(t, "つ")) own = native_count(v);
            else if (starts(t, "人") && !starts(t, "人前") && !starts(t, "人称"))
                own = v == 1 ? "ひとり" : v == 2 ? "ふたり" : 0;
            else if ((starts(t, "歳") || starts(t, "才")) && v == 20) own = "はたち";
            if (own) {
                push_text(&n, own, P);
                *counted = 1; *rc = n.rc; return len + 3;
            }
        }
        if (n.last == WNONE) {
            size_t c;
            const counter_t *native = counter_at(s + len, &c);
            if (native && native->read && (native->how & N2) && (v == 1 || v == 2)) {
                push_text(&n, v == 1 ? "ひと" : "ふた", P);
                push_text(&n, native->read, P);
                *counted = 1; *rc = n.rc; return len + c;
            }
            /* いっせんまん, but せんえん */
            if (v == 1000 && (starts(s + len, "万") || starts(s + len, "億") || starts(s + len, "兆")))
                push(&n, 1);
            push_integer(&n, v);
        }
        /* 3万5000, 1億2000万, 5千万 */
        for (;;) {
            const char *t = s + len;
            int w = starts(t, "万") ? WMAN : starts(t, "億") ? WOKU : starts(t, "兆") ? WCHO :
                    starts(t, "千") ? W1000 : starts(t, "百") ? W100 : WNONE;
            size_t c;
            if (w == WNONE) break;
            if (w < WMAN && !starts(t + 3, "万") && !starts(t + 3, "億") && !counter_at(t + 3, &c)) break;
            push(&n, w); len += 3; exact = 0;
            if (digit_at(s + len, &d) && d) {
                k = digits_at(s + len, &count, &v);
                if (count > 4) break;
                push_integer(&n, v); len += k;
            }
        }
    }

    {
        const counter_t *c;
        /* 3分の1, but 5分の遅れ */
        if (starts(s + len, "分の") && digit_at(s + len + 6, &d)) {
            push_text(&n, "ぶんの", P); len += 6;
        } else if (starts(s + len, "日") && !starts(s + len, "日本")) {
            push_text(&n, "にち", P); len += 3; *counted = 1;
        } else if ((c = counter_at(s + len, &k)) != NULL && c->read) {
            push_text(&n, c->read, c->how); len += k; *counted = 1;
        } else if ((flags & KANA_KEEP_ASCII) && is_letter((unsigned char)s[len]) && exact) {
            *rc = (int)len; return 0;           /* 5G, 3D */
        }
    }
    join(&n, P);
    /* 1-2-3 in an address */
    if (!*counted && exact && (k = mark_at(s + len, '-')) != 0 && digit_at(s + len + k, &d)) {
        push_text(&n, "の", P); *rc = n.rc; return len + k;
    }
    /* 3〜5個 */
    k = *(s + len) == '~' ? 1 : starts(s + len, "〜") || starts(s + len, "～") ? 3 : 0;
    if (k && digit_at(s + len + k, &d)) { push_text(&n, "から", P); len += k; }
    *rc = n.rc;
    return len;
}
#else
typedef int kana_num_unused;
#endif

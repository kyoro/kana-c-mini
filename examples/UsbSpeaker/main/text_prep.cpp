#include "text_prep.h"
#include <cstdint>
#include <cstring>

namespace {
// Next code point, or 0xFFFFFFFF for a malformed sequence (one byte is skipped).
uint32_t next(const std::string &s, size_t &i) {
  uint8_t c = s[i++];
  if (c < 0x80) return c;
  int more = c >= 0xF0 && c < 0xF5 ? 3 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xC2 && c < 0xE0 ? 1 : 0;
  if (!more || i + more > s.size()) return 0xFFFFFFFF;
  uint32_t v = c & (0x3F >> more);
  for (int k = 0; k < more; k++) {
    uint8_t d = s[i + k];
    if ((d & 0xC0) != 0x80) return 0xFFFFFFFF;
    v = v << 6 | (d & 0x3F);
  }
  static const uint32_t smallest[] = {0, 0x80, 0x800, 0x10000};
  if (v < smallest[more] || v > 0x10FFFF || (v >= 0xD800 && v < 0xE000)) return 0xFFFFFFFF;
  i += more;
  return v;
}

void put(std::string &s, uint32_t c) {
  if (c < 0x80) s += char(c);
  else if (c < 0x800) { s += char(0xC0 | c >> 6); s += char(0x80 | (c & 63)); }
  else if (c < 0x10000) { s += char(0xE0 | c >> 12); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); }
  else { s += char(0xF0 | c >> 18); s += char(0x80 | (c >> 12 & 63)); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); }
}

bool isHiragana(uint32_t c) { return c >= 0x3041 && c <= 0x3096; }
bool isKana(uint32_t c) { return isHiragana(c) || (c >= 0x30A1 && c <= 0x30FA) || c == 0x30FC; }
bool isKanji(uint32_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || c == 0x3005 || c == 0x3006; }

// か -> が (mark 1), は -> ぱ (mark 2). 0 if there is no such letter.
uint32_t voiced(uint32_t c, int mark) {
  if (c < 0x3041 || c > 0x30FF) return 0;
  uint32_t shift = c >= 0x30A1 ? 0x60 : 0, h = c - shift;
  if (h >= 0x306F && h <= 0x307B && (h - 0x306F) % 3 == 0) return c + mark;
  if (mark != 1) return 0;
  if (h == 0x3046) return 0x3094 + shift;
  if ((h >= 0x304B && h <= 0x3061 && (h - 0x304B) % 2 == 0) || h == 0x3064 || h == 0x3066 || h == 0x3068) return c + 1;
  return 0;
}

const uint16_t HALF[] = {  // U+FF61 to U+FF9D
  0x3002,0x300C,0x300D,0x3001,0x30FB,0x30F2,0x30A1,0x30A3,0x30A5,0x30A7,0x30A9,0x30E3,0x30E5,0x30E7,0x30C3,0x30FC,
  0x30A2,0x30A4,0x30A6,0x30A8,0x30AA,0x30AB,0x30AD,0x30AF,0x30B1,0x30B3,0x30B5,0x30B7,0x30B9,0x30BB,0x30BD,
  0x30BF,0x30C1,0x30C4,0x30C6,0x30C8,0x30CA,0x30CB,0x30CC,0x30CD,0x30CE,0x30CF,0x30D2,0x30D5,0x30D8,0x30DB,
  0x30DE,0x30DF,0x30E0,0x30E1,0x30E2,0x30E4,0x30E6,0x30E8,0x30E9,0x30EA,0x30EB,0x30EC,0x30ED,0x30EF,0x30F3};

const struct { uint32_t from; const char *to; } REPLACE[] = {
  {0x9AD9,"高"},{0xFA11,"崎"},{0x5D5C,"崎"},{0x6FF5,"浜"},{0x2000B,"丈"},{0x20BB7,"吉"},{0xFA19,"神"},{0xFA1A,"祥"},
  {0xFA1B,"福"},{0xFA10,"塚"},{0xFA12,"晴"},
  {0x338F,"kg"},{0x339C,"mm"},{0x339D,"cm"},{0x339E,"km"},{0x338E,"mg"},{0x33A1,"平方メートル"},{0x33A5,"立方メートル"},
  {0x3231,"株式会社"},{0x3232,"有限会社"},{0x2116,"ナンバー"},{0x2121,"電話"},{0x3012,"郵便番号"},
  {0x00D7,"かける"},{0x00F7,"わる"},{0x00B1,"プラスマイナス"},{0x2260,"ノットイコール"},{0x221E,"無限大"},{0x20AC,"ユーロ"},{0x00A3,"ポンド"},
  {0x2212,"-"},{0x2010,"-"},{0x2011,"-"},{0x2013,"-"},{0xFF5E,"〜"},{0x2025,"…"},{0x22EF,"…"},{0x2027,"・"},{0x2022,"・"},
  {0x00A5,"円"},{0xFFE5,"円"},{0x00B0,"度"}};
}

std::string normalizeText(const std::string &in, std::string &left_out) {
  std::string out;
  uint32_t last = 0;                      // last code point written
  size_t lastAt = 0;
  auto emit = [&](uint32_t c) { lastAt = out.size(); put(out, c); last = c; };
  auto emitText = [&](const char *s) { std::string t = s; for (size_t k = 0; k < t.size();) emit(next(t, k)); };
  auto pause = [&] {
    if (last && !strchr(" \n,.!?", int(last < 0x80 ? last : 'x')) && last != 0x3001 && last != 0x3002) emit(0x3001);
  };
  for (size_t i = 0; i < in.size();) {
    uint32_t c = next(in, i);
    if (c == 0xFFFFFFFF || (c >= 0xFE00 && c <= 0xFE0F) || c == 0x200B || c == 0x200D || c == 0xFEFF) continue;
    if (c >= 0xFF01 && c <= 0xFF5D) c -= 0xFEE0;                       // fullwidth ASCII
    if (c >= 0xFF61 && c <= 0xFF9D) c = HALF[c - 0xFF61];
    // Dakuten: halfwidth, combining (file names of macOS) or standalone.
    int mark = c == 0xFF9E || c == 0x3099 || c == 0x309B ? 1 : c == 0xFF9F || c == 0x309A || c == 0x309C ? 2 : 0;
    if (mark) {
      if (uint32_t v = voiced(last, mark)) { out.resize(lastAt); emit(v); }
      continue;
    }
    if (c == 0x2103) { emitText("度"); continue; }
    if (c >= 0x2460 && c <= 0x2473) {                                // ①
      emitText(std::to_string(c - 0x245F).c_str());
      size_t k = i;
      if (k < in.size() && !isKanji(next(in, k))) pause();
      continue;
    }
    if (c >= 0x2160 && c <= 0x216B) { emitText(std::to_string(c - 0x215F).c_str()); continue; }            // Ⅲ
    bool done = false;
    for (auto &r : REPLACE) if (r.from == c) { emitText(r.to); done = true; break; }
    if (done) continue;
    if (c == '\t' || c == 0x3000 || c == 0xA0) c = ' ';
    if (c < 0x20 && c != '\n') continue;
    bool ok = c < 0x7F ? c == '\n' || (c >= 0x20 && !strchr("\\^`{|}", int(c))) : isKana(c) || isKanji(c) ||
              c == 0x3001 || c == 0x3002 || c == 0x30FB || c == 0x2026 || c == 0x301C ||
              (c >= 0x300C && c <= 0x300F);
    if (ok) { emit(c); continue; }
    pause();
    bool bracket = c == '{' || c == '}' || c == 0x201C || c == 0x201D || (c >= 0x3008 && c <= 0x301B);
    if (!bracket) put(left_out, c);                                    // emoji, arrows, ...
  }
  return out;
}

std::vector<std::string> splitSentences(const std::string &s) {
  constexpr size_t LONG = 300, SEGMENT = 240;   // UTF-8 bytes; kana_convert takes 384 between pauses
  std::vector<std::string> list;
  std::string cur;
  size_t segment = 0, cut = 0;                  // start of the segment without a pause; a good place for one
  uint32_t last = 0;
  auto flush = [&] { if (!cur.empty()) list.push_back(cur); cur.clear(); segment = cut = 0; };
  for (size_t i = 0; i < s.size();) {
    size_t at = i;
    uint32_t c = next(s, i);
    bool end = c == 0x3002 || c == '!' || c == '?' || c == '\n';
    bool wasEnd = last == 0x3002 || last == '!' || last == '?' || last == '\n';
    if (wasEnd && !end && c != ')' && c != 0x300D && c != 0x300F) flush();
    if (isHiragana(last) && !isHiragana(c) && c != 0x30FC) cut = cur.size();
    if (cur.size() - segment >= SEGMENT) {      // no punctuation at all: add a pause, after a particle if possible
      size_t p = cut > segment ? cut : cur.size();
      std::string rest = cur.substr(p);
      cur.resize(p);
      cur += "、";
      flush();
      cur = rest;
    }
    if (c != '\n') cur.append(s, at, i - at);
    if (c == 0x3001 || c == ',' || c == ' ' || end) {
      segment = cur.size();
      if (c == 0x3001 && cur.size() >= LONG) flush();
    }
    last = c;
  }
  flush();
  return list;
}

void dropUnreadable(std::string &kana, std::string &left_out) {
  std::string out;
  for (size_t i = 0; i < kana.size();) {
    uint32_t c = next(kana, i);
    if (c != 0xFFFFFFFF) put(isKanji(c) ? left_out : out, c);
  }
  kana.swap(out);
}

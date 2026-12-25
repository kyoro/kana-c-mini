// Host test of the text and loudness code of examples/UsbSpeaker, without Koyori.
#include "../examples/UsbSpeaker/main/loudness.h"
#include "../examples/UsbSpeaker/main/resampler.h"
#include "../examples/UsbSpeaker/main/text_prep.h"
#include "kana_c.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static kana_reader_t reader;
static kana_workspace_t work;

// The kana of all sentences. Fails if a sentence is refused.
static bool read(const std::string &text, std::string &kana, std::string &left) {
  static char buf[4096];
  kana.clear(); left.clear();
  for (auto &s : splitSentences(normalizeText(text, left))) {
    int rc = kana_convert(&reader, &work, s.c_str(), buf, sizeof buf,
                          KANA_SPOKEN | KANA_KEEP_ASCII | KANA_NUMBERS | KANA_GUESS_UNKNOWN);
    if (rc < 0) { printf("%d for %s\n", rc, s.c_str()); return false; }
    std::string k = buf;
    dropUnreadable(k, left);
    kana += k;
  }
  return true;
}

int main(int argc, char **argv) {
  CHECK(argc == 2);
  FILE *f = fopen(argv[1], "rb");
  CHECK(f);
  fseek(f, 0, SEEK_END);
  size_t n = size_t(ftell(f));
  rewind(f);
  std::vector<uint32_t> blob(n / 4 + 1);
  CHECK(fread(blob.data(), 1, n, f) == n);
  fclose(f);
  CHECK(kana_open(&reader, blob.data(), n) == KANA_OK);

  std::string k, left;
  const struct { const char *text, *kana, *left; } cases[] = {
    {"今日は12月24日です。", "きょーわじゅーにがつにじゅーよっかです。", ""},
    {"再生🎉します", "さいせー、します", "🎉"},
    {"髙橋さん", "たかはしさん", ""},
    {"ﾊﾝｶｸ ｶﾞｷﾞﾊﾟ", "はんかく がぎぱ", ""},
    {"か\u3099くや", "がくや", ""},
    {"①番の“特急”", "いちばんの、とっきゅー、", ""},
    {"25.3℃", "にじゅーごてんさんど", ""},
    {"\xff\xe3\x81こわれた", "こわれた", ""},
    {"🎉", "", "🎉"},
  };
  for (auto &c : cases) {
    CHECK(read(c.text, k, left));
    if (k != c.kana || left != c.left) { printf("%s -> %s [%s], expected %s [%s]\n", c.text, k.c_str(), left.c_str(), c.kana, c.left); return 1; }
  }

  // Any text is accepted, with or without punctuation.
  std::string long_text;
  for (int i = 0; i < 60; i++) long_text += "今日はとても天気が良いので公園まで散歩に出かけてから";
  CHECK(read(long_text, k, left) && left.empty());
  CHECK(read(std::string(8000, 'a'), k, left));
  std::mt19937 random(1);
  const char *parts[] = {"漢字", "東京", "は", "ー", "、", "。", "！", "3", "本", "a", " ", "🎉", "\xe3", "ﾞ", "〜", "驫", "「", "\n", "①", "{"};
  for (int i = 0; i < 3000; i++) {
    std::string t;
    for (int j = random() % 300; j > 0; j--) t += random() % 8 ? parts[random() % 20] : std::string(1, char(random()));
    CHECK(read(t, k, left));
  }

  // Louder than the input, never clipped, at every rate of the same length.
  std::vector<int16_t> in(24000), loud(24000), out;
  for (int i = 0; i < 24000; i++) in[i] = int16_t(3000 * sin(i * .05) * (1 + sin(i * .0007)) + int(random() % 400) - 200);
  Loudness l;
  for (int i = 0; i < 24000; i += 100) l.process(&in[i], &loud[i], 100);
  double a = 0, b = 0;
  int peak = 0;
  for (int i = 0; i < 24000; i++) { a += double(in[i]) * in[i]; b += double(loud[i]) * loud[i]; peak = std::max(peak, abs(loud[i])); }
  CHECK(b > 4 * a);
  CHECK(peak < 32000);
  static Resampler r;
  for (uint32_t rate : {16000u, 44100u, 48000u}) {
    r.begin(rate);
    out.clear();
    for (size_t i = 0; i < loud.size();) out.push_back(r.next([&] { return i < loud.size() ? float(loud[i++]) : 0.f; }));
    CHECK(abs(int(out.size()) - int(rate)) <= 3);
  }
  puts("usb speaker: PASS");
  return 0;
}

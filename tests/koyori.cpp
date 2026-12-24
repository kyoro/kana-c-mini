// KanaKoyori with the stub engine in tests/stubs. Usage: koyori DICTIONARY
#include "KanaKoyori.h"
#include <cstdio>
#include <fstream>
#include <iterator>
static int fails;
#define CHECK(x) do { if (!(x)) { fails++; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static KanaKoyori tts;
struct Output : KoyoriOutput { bool write(const int16_t *, size_t) override { return true; } };
static bool pcm(const int16_t *, int) { return true; }
int main(int argc, char **argv) {
  if (argc != 2) return 2;
  std::ifstream f(argv[1], std::ios::binary);
  std::vector<char> d((std::istreambuf_iterator<char>(f)), {});
  auto &said = tts.voice.said;
  CHECK(!tts.speakJapanese("はい。") && tts.status() == KANA_EARG);
  CHECK(!tts.begin(pcm, d.data(), 8));
  CHECK(tts.begin(pcm, d.data(), d.size()));
  Output out;
  CHECK(tts.begin(out, d.data(), d.size()));

  CHECK(tts.speakJapanese("今日は良い天気です。3本の傘。"));
  CHECK(said.size() == 2 && said[0] == "きょーわよいてんきです。" && said[1] == "さんぼんのかさ。");
  said.clear();
  // Longer than the engine takes at once: several pieces, nothing lost.
  CHECK(tts.speakJapanese("本日のご利用ありがとうございます本日のご利用ありがとうございます本日のご利用ありがとうございます。"));
  std::string all;
  for (auto &s : said) { CHECK(s.size() <= 90); all += s; }
  CHECK(said.size() > 1 && all == tts.reading());
  said.clear();
  CHECK(tts.speakJapanese("。\n。") && said.empty());
  CHECK(!tts.speakJapanese("はい。鿿。") && said.empty() && tts.status() == KANA_UNCONVERTED);
  CHECK(std::string(tts.error()).find("reading") != std::string::npos);
  CHECK(!tts.speakJapanese("a@b") && said.empty());
  tts.voice.onPlay = [] { tts.stop(); };
  CHECK(!tts.speakJapanese("はい。はい。はい。") && said.size() == 1 && tts.status() == KANA_ESPEECH);
  printf("KanaKoyori: %d failures\n", fails);
  return fails != 0;
}

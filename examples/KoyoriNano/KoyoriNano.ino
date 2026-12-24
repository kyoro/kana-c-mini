// KoyoriNano v2.0.1 + M5Unified/M5GFX + ESP32 Arduino core 3.x.
// Flash a KRD1 file into a data partition named "dict" before running.
// No Koyori source, model or weights are included in Kana-C Mini.
#include <kana_c.h>
#include <KoyoriNano.h>
#include <KoyoriNanoM5.h>
#include <esp_partition.h>

static kana_reader_t reader;
static kana_workspace_t work;
static esp_partition_mmap_handle_t dictionaryMap;
static KoyoriNanoM5 speaker;
static KoyoriNano voice;
static char reading[512], piece[256];

static bool initDictionary() {
  const esp_partition_t *p = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "dict");
  if (!p) return false;
  const void *blob = nullptr;
  if (esp_partition_mmap(p, 0, p->size, ESP_PARTITION_MMAP_DATA,
                        &blob, &dictionaryMap) != ESP_OK) return false;
  if (kana_open(&reader, blob, p->size) != KANA_OK) {
    esp_partition_munmap(dictionaryMap);
    return false;
  }
  // Keep partition mapped throughout reader lifetime.
  return true;
}

static bool speakJapanese(const char *text) {
  // Unknown Kanji and errors must not be sent silently to the voice engine.
  int rc = kana_convert(&reader, &work, text, reading, sizeof reading,
                        KANA_SPOKEN | KANA_KEEP_ASCII | KANA_NUMBERS);
  if (rc != KANA_OK) {
    Serial.printf("Kana-C status %d: %s\n", rc, reading);
    return false;
  }
  Serial.println(reading);
  // Koyori takes at most 64 phonemes at a time: shorten a piece if refused.
  for (const char *p = reading; *p;) {
    size_t n = 0;
    for (size_t limit = 120; limit >= 45; limit -= 15) {
      n = kana_chunk(p, limit);
      memcpy(piece, p, n);
      piece[n] = 0;
      if (voice.prepare(piece)) break;
      if (!strcmp(voice.error(), "no speech")) { piece[0] = 0; break; }
      if (limit == 45) {
        Serial.printf("Koyori prepare: %s\n", voice.error());
        return false;
      }
    }
    if (piece[0] && !voice.play()) return false;
    p += n;
  }
  return true;
}
void setup() {
  Serial.begin(115200);
  if (!initDictionary() || !speaker.begin() || !voice.begin(speaker)) {
    Serial.println("Initialization failed; check dict partition and Koyori setup.");
    return;
  }
  speakJapanese("こんにちは、今日は良い天気です。");
  speakJapanese("温度上昇を検知しました。");
  speakJapanese("12月24日、午後7時30分です。");
}
void loop() { delay(10); }

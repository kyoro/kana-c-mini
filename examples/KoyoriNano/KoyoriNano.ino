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
static char reading[256];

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
  // Short phrases only: Koyori's own frontend supports at most 64 phonemes.
  // Unknown Kanji and errors must not be sent silently to the voice engine.
  int rc = kana_koyori_prepare(&reader, &work, text, reading, sizeof reading);
  if (rc != KANA_OK) {
    Serial.printf("Kana-C status %d: %s\n", rc, reading);
    return false;
  }
  Serial.println(reading);
  if (!voice.prepare(reading)) {
    Serial.printf("Koyori prepare: %s\n", voice.error());
    return false;
  }
  return voice.play();
}
void setup() {
  Serial.begin(115200);
  if (!initDictionary() || !speaker.begin() || !voice.begin(speaker)) {
    Serial.println("Initialization failed; check dict partition and Koyori setup.");
    return;
  }
  speakJapanese("こんにちは、今日は良い天気です。");
  speakJapanese("温度上昇を検知しました。");
}
void loop() { delay(10); }

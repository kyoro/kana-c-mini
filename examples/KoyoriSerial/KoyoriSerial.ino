// Kanji text -> Kana-C Mini -> Koyori-TTS Nano v2.0.1, internal SRAM only.
// Send one UTF-8 line over USB serial; capture.py saves the PCM as WAV.
// Flash a KRD1 dictionary into the data partition "dict" first.
#include <kana_c.h>
#include <KoyoriNano.h>
#include <esp_partition.h>
#include <esp_heap_caps.h>

static kana_reader_t reader;
static kana_workspace_t work;       // never on a task stack
static KoyoriNano voice;
static char line[512], kana[1024], chunk[256];
static bool sendPcm;
static uint32_t samples, firstPcm;

static bool onPcm(const int16_t *pcm, int n) {
  static char hex[128 * 4 + 1];
  if (!samples) firstPcm = micros();
  samples += n;
  if (!sendPcm) return true;
  for (int at = 0; at < n; at += 128) {
    int m = min(n - at, 128);
    for (int i = 0; i < m; i++) snprintf(hex + 4 * i, 5, "%04x", uint16_t(pcm[at + i]));
    Serial.printf("P\t%s\n", hex);
  }
  return true;
}

static bool openDictionary() {
  const esp_partition_t *p = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "dict");
  const void *blob;
  static esp_partition_mmap_handle_t map;   // stays mapped
  return p && esp_partition_mmap(p, 0, p->size, ESP_PARTITION_MMAP_DATA, &blob, &map) == ESP_OK &&
         kana_open(&reader, blob, p->size) == KANA_OK;
}

// Koyori takes at most 64 phonemes, silence included. Start with a generous
// piece and shorten it only if Koyori refuses.
static size_t prepareNext(const char *text) {
  for (size_t limit = 180; limit >= 45; limit -= 15) {
    size_t n = kana_chunk(text, limit);
    memcpy(chunk, text, n);
    chunk[n] = 0;
    if (voice.prepare(chunk)) return n;
  }
  return 0;
}

static void speak(const char *text) {
  uint32_t t0 = micros();
  int rc = kana_convert(&reader, &work, text, kana, sizeof kana,
                        KANA_SPOKEN | KANA_KEEP_ASCII | KANA_NUMBERS);
  uint32_t t1 = micros();
  Serial.printf("K\t%d\t%u\t%s\n", rc, unsigned(t1 - t0), kana);
  // Do not speak text with unread kanji or errors.
  if (rc != KANA_OK) { Serial.println("END\tkana"); return; }
  for (const char *p = kana; *p;) {
    uint32_t a = micros();
    size_t n = prepareNext(p);
    uint32_t b = micros();
    if (!n) {
      // Punctuation alone has nothing to say.
      if (!strcmp(voice.error(), "no speech")) { p += kana_chunk(p, 180); continue; }
      Serial.printf("END\tkoyori: %s\n", voice.error());
      return;
    }
    samples = 0;
    bool ok = voice.play();
    uint32_t c = micros();
    Serial.printf("C\t%d\t%d\t%u\t%u\t%u\t%u\t%s\t%s\n", ok, voice.phoneCount(), unsigned(b - a),
                  unsigned(firstPcm - b), unsigned(c - b), unsigned(samples), chunk, voice.phones());
    p += n;
  }
  Serial.println("END\tok");
}

void setup() {
  Serial.setTxBufferSize(4096);
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  delay(1500);
  bool ok = openDictionary() && voice.begin(onPcm);
  Serial.printf("READY\t%d\n", ok);
}

void loop() {
  static size_t n;
  while (Serial.available()) {
    int c = Serial.read();
    if (c != '\n') { if (n < sizeof line - 1) line[n++] = c; continue; }
    line[n] = 0; n = 0;
    if (!strcmp(line, "PCM 1")) sendPcm = true;
    else if (!strcmp(line, "PCM 0")) sendPcm = false;
    else if (!strcmp(line, "MEM"))
      Serial.printf("M\t%u\t%u\t%u\t%u\nEND\tok\n", unsigned(sizeof work),
                    unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                    unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)), unsigned(ESP.getPsramSize()));
    else if (*line) speak(line);
  }
  delay(1);
}

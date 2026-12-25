#include "speech.h"
#include <atomic>
#include <cinttypes>
#include <cstdio>
#include "KoyoriVoice.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "kana_esp32.h"
#include "loudness.h"
#include "text_prep.h"
#include "usb_speaker.h"

static const char *TAG = "speech";

namespace {
constexpr int LINES = 64;
struct Item { std::string *text; uint32_t epoch; };
QueueHandle_t queue;
kana_reader_t reader;
kana_workspace_t work;
char kana[4096];
koyori::Voice voice;
Loudness loudness;
std::atomic<uint32_t> epoch{0};      // stop() makes everything older void
uint32_t currentEpoch, currentSession;
int64_t started, firstSound;

bool stopped() { return epoch != currentEpoch; }
bool lost() { return !speaker::ready() || speaker::session() != currentSession; }

bool send(const int16_t *pcm, int n) {
  int16_t loud[128];
  if (stopped() || lost()) return false;
  loudness.process(pcm, loud, n);
  if (!firstSound) firstSound = esp_timer_get_time();
  while (!speaker::write(loud, n, 100)) if (stopped() || lost()) return false;
  return true;
}

// One sentence in kana, in pieces of at most 64 phones.
bool speakKana(const std::string &k) {
  for (size_t at = 0; at < k.size();) {
    size_t limit = 120, n;
    bool ok;
    for (;;) {
      n = kana_chunk(k.c_str() + at, limit);
      ok = voice.prepare(k.substr(at, n));
      const std::string &e = voice.error();
      if (ok || limit < 12 || (e.find(" phones") == std::string::npos && e != "too long")) break;
      limit = n - n / 8 - 1;
    }
    if (ok) {
      if (!voice.play(send)) return false;
    } else if (voice.error() != "no speech") {
      ESP_LOGW(TAG, "skipped \"%s\": %s", k.substr(at, n).c_str(), voice.error().c_str());
    }
    at += n;
  }
  return true;
}

// False if it was stopped or the speaker went away.
bool speak(const std::string &text) {
  loudness.reset();
  firstSound = 0;
  std::string leftOut;
  const std::vector<std::string> sentences = splitSentences(normalizeText(text, leftOut));
  if (!leftOut.empty()) printf("  left out: %s\n", leftOut.c_str());
  for (const std::string &s : sentences) {
    int rc = kana_convert(&reader, &work, s.c_str(), kana, sizeof kana,
                          KANA_SPOKEN | KANA_KEEP_ASCII | KANA_NUMBERS | KANA_GUESS_UNKNOWN);
    if (rc < 0) { ESP_LOGW(TAG, "skipped \"%s\": error %d", s.c_str(), rc); continue; }
    std::string k = kana;
    leftOut.clear();
    dropUnreadable(k, leftOut);
    printf("  %s%s\n", k.c_str(), rc & KANA_GUESSED ? "  (partly guessed)" : "");
    if (!leftOut.empty()) printf("  left out: %s\n", leftOut.c_str());
    if (!speakKana(k)) return false;
  }
  static const int16_t silence[128] = {};       // brings out what the limiter still holds
  if (firstSound && !send(silence, 128)) return false;
  while (!speaker::idle()) {
    if (stopped() || lost()) return false;
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  return !lost();
}

void speechTask(void *) {
  for (Item item;;) {
    xQueueReceive(queue, &item, portMAX_DELAY);
    currentEpoch = item.epoch;
    for (int attempt = 1; !stopped(); attempt++) {
      if (!speaker::ready()) {
        printf("WAITING for the USB speaker\n");
        while (!speaker::ready() && !stopped()) vTaskDelay(pdMS_TO_TICKS(20));
        if (stopped()) break;
      }
      currentSession = speaker::session();
      printf("SPEAK %s\n", item.text->c_str());
      speaker::fullVolume();
      started = esp_timer_get_time();
      if (speak(*item.text)) {
        printf("DONE  first sound after %d ms, %.1f s in all\n",
               firstSound ? int((firstSound - started) / 1000) : 0, (esp_timer_get_time() - started) / 1e6);
        break;
      }
      if (stopped()) break;
      if (attempt == 10) { printf("GIVING UP: the speaker disappears every time\n"); break; }
      printf("INTERRUPTED: the speaker went away; this line will be read again\n");
    }
    if (stopped()) { speaker::discard(); printf("STOPPED\n"); }
    delete item.text;
  }
}
}

namespace speech {
bool begin() {
  int rc = kana_open_partition(&reader, "dict");
  if (rc != KANA_OK) { ESP_LOGE(TAG, "no dictionary in the partition \"dict\" (%d)", rc); return false; }
  queue = xQueueCreate(LINES, sizeof(Item));
  return xTaskCreatePinnedToCore(speechTask, "speech", 24576, nullptr, 5, nullptr, 1) == pdPASS;
}

bool enqueue(std::string line) {
  Item item = {new std::string(std::move(line)), epoch};
  if (xQueueSend(queue, &item, 0) == pdTRUE) return true;
  delete item.text;
  return false;
}

void stop() { epoch++; }
int waiting() { return uxQueueMessagesWaiting(queue); }
}

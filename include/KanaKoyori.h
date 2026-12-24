// Kanji text to speech in one call, with Koyori-TTS Nano (installed separately;
// its model and voice terms apply). Everything is in this header, so projects
// that do not include it do not need Koyori.
//
//   KoyoriNanoI2S speaker;                  // any KoyoriOutput or PCM callback
//   KanaKoyori tts;                         // global: about 9 KB
//   speaker.begin(BCLK, WS, DOUT);
//   tts.begin(speaker);                     // dictionary in partition "dict"
//   tts.speakJapanese("今日は12月24日です。");
#pragma once
#include <KoyoriNano.h>
#include <atomic>
#include <cstring>
#include "kana_speech.h"
#ifdef ESP_PLATFORM
#include "kana_esp32.h"
#endif

// Buffer for readings: about 4 times the longest sentence, in UTF-8 bytes.
#ifndef KANA_SPEECH_BYTES
#define KANA_SPEECH_BYTES 1536
#endif

class KanaKoyori {
public:
  KanaKoyori() = default;
  KanaKoyori(const KanaKoyori &) = delete;
  KanaKoyori &operator=(const KanaKoyori &) = delete;

#ifdef ESP_PLATFORM
  // out: a KoyoriOutput, or a function bool(const int16_t *pcm, int samples).
  template <class Output> bool begin(Output &&out, const char *partition = "dict") {
    if (!reader.ready) status_ = kana_open_partition(&reader, partition);
    return reader.ready && voice.begin(out);
  }
#endif
  // The dictionary must stay readable, 4-byte aligned.
  template <class Output> bool begin(Output &&out, const void *dictionary, size_t bytes) {
    status_ = kana_open(&reader, dictionary, bytes);
    return status_ == KANA_OK && voice.begin(out);
  }

  // Returns when all is spoken. Says nothing if part of the text has no reading.
  bool speakJapanese(const char *text) {
    stopping = false;
    kana_speech_t s = {&reader, &work, text_, sizeof text_, flags, 120, say, this};
    status_ = kana_speak(&s, text);
    return status_ >= 0 && !(status_ & KANA_UNCONVERTED);
  }
#ifdef ARDUINO
  bool speakJapanese(const String &text) { return speakJapanese(text.c_str()); }
#endif

  // From another task: ends speakJapanese early.
  void stop() { stopping = true; voice.stop(); }

  int status() const { return status_; }          // of kana_speak
  const char *error() const {
    const char *e = status_ == KANA_ESPEECH && !stopping ? voice.error() : "";
    return *e ? e : kana_status_text(status_);
  }
  const char *reading() const { return text_; }   // last sentence, in kana

  KoyoriNano voice;                               // setVolume, setSpeed, setPitch
  unsigned flags = KANA_SPOKEN | KANA_KEEP_ASCII | KANA_NUMBERS;

private:
  static int say(void *self, const char *kana) {
    KanaKoyori &k = *static_cast<KanaKoyori *>(self);
    if (k.stopping) return -1;
    if (!k.voice.prepare(kana)) {
      if (!std::strcmp(k.voice.error(), "no speech")) return 0;   // punctuation only
      return std::strstr(k.voice.error(), " phones") || !std::strcmp(k.voice.error(), "too long")
             ? KANA_SAY_SHORTER : -1;
    }
    return !k.stopping && k.voice.play() ? 0 : -1;
  }
  kana_reader_t reader = {};
  kana_workspace_t work;
  char text_[KANA_SPEECH_BYTES] = "";
  int status_ = KANA_OK;
  std::atomic<bool> stopping{false};
};

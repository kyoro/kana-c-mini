// Kanji text to an M5Stack speaker (Atom S3R with Echo Base) through M5Unified.
// Libraries: Kana-C Mini, KoyoriNano v2.0.1, M5Unified, M5GFX; ESP32 core 3.x.
// Flash a KRD1 dictionary into a data partition named "dict" first.
#include <M5Unified.h>
#include <KanaKoyori.h>
#include <KoyoriNanoM5.h>

KoyoriNanoM5 speaker;
KanaKoyori tts;

void say(const char *text) {
  bool ok = tts.speakJapanese(text);
  Serial.printf("%s: %s\n", ok ? "spoken" : tts.error(), tts.reading());
}

void setup() {
  Serial.begin(115200);
  if (!speaker.begin() || !tts.begin(speaker)) {
    Serial.printf("Cannot start: %s\n", tts.error());
    return;
  }
  say("こんにちは、今日は良い天気です。");
  say("温度上昇を検知しました。12月24日、午後7時30分です。");
}
void loop() { delay(10); }

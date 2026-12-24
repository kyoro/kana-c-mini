// Kanji text to an I2S amplifier such as the MAX98357A.
// `pio run -t upload` writes this program and the dictionary.
#include <KanaKoyori.h>
#include <KoyoriNanoI2S.h>

// Pins to the amplifier: BCLK, LRC (WS), DIN. Set for the XIAO ESP32-S3 (D0 to D2).
constexpr int BCLK = 1, WS = 2, DOUT = 3;

KoyoriNanoI2S speaker;
KanaKoyori tts;

void say(const char *text) {
  bool ok = tts.speakJapanese(text);
  Serial.printf("%s: %s\n", ok ? "spoken" : tts.error(), tts.reading());
}

void setup() {
  Serial.begin(115200);
  if (!speaker.begin(BCLK, WS, DOUT) || !tts.begin(speaker)) {
    Serial.printf("Cannot start: %s\n", tts.error());
    return;
  }
  tts.voice.setVolume(30);
  say("こんにちは。今日は12月24日、気温は8.5度です。");
}

void loop() { delay(10); }

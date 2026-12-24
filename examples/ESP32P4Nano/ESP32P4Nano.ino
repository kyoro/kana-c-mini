// Kanji text to the speaker connector of a Waveshare ESP32-P4-NANO
// (ES8311 codec, NS4150B amplifier, 8 ohm 2 W speaker).
// `pio run -t upload` writes this program and the dictionary.
#include <KanaKoyori.h>
#include <KoyoriNanoI2S.h>
#include "Es8311.h"

// For another board with an ES8311, change these.
constexpr int SDA_PIN = 7, SCL_PIN = 8;               // codec control
constexpr int BCLK = 12, WS = 10, DOUT = 9;           // I2S to the codec
constexpr int AMPLIFIER = 53;                         // high: on

KoyoriNanoI2S speaker;
KanaKoyori tts;

void say(const char *text) {
  bool ok = tts.speakJapanese(text);
  Serial.printf("%s: %s\n", ok ? "spoken" : tts.error(), tts.reading());
}

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);
  if (!speaker.begin(BCLK, WS, DOUT)) { Serial.println("I2S failed"); return; }
  if (!es8311Begin(Wire)) { Serial.println("ES8311 not found"); return; }
  if (!tts.begin(speaker)) { Serial.printf("Cannot start: %s\n", tts.error()); return; }
  pinMode(AMPLIFIER, OUTPUT);
  digitalWrite(AMPLIFIER, HIGH);
  tts.voice.setVolume(60);
  say("こんにちは。漢字かな交じり文を、このボードだけで読み上げています。");
}

void loop() { delay(10); }

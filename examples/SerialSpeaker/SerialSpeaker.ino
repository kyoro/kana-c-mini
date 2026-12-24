// Type Japanese into the serial monitor and hear it from the speaker.
// ESP32-S3 with an I2S amplifier (MAX98357A), or Waveshare ESP32-P4-NANO.
//
//   今日は12月24日です。   speaks the line
//   !                      stops
//   /v 30   /s 1.2   /p 1  volume 0-100, speed and pitch 0.5-2
#include <KanaKoyori.h>
#include <KoyoriNanoI2S.h>
#include <atomic>

#if CONFIG_IDF_TARGET_ESP32P4                        // Waveshare ESP32-P4-NANO
#include "Es8311.h"
constexpr int BCLK = 12, WS = 10, DOUT = 9, SDA_PIN = 7, SCL_PIN = 8, AMPLIFIER = 53;
constexpr int VOLUME = 60;
#else                                                // XIAO ESP32-S3: D0, D1, D2
constexpr int BCLK = 1, WS = 2, DOUT = 3;            // to BCLK, LRC, DIN
constexpr int VOLUME = 30;
#endif

KoyoriNanoI2S speaker;
KanaKoyori tts;
TaskHandle_t speech;
std::atomic<bool> speaking{false};
char line[1024], text[sizeof line];
size_t used;
bool overflow;

bool startSpeaker() {
  if (!speaker.begin(BCLK, WS, DOUT)) return false;
#if CONFIG_IDF_TARGET_ESP32P4
  Wire.begin(SDA_PIN, SCL_PIN);
  if (!es8311Begin(Wire)) return false;
  pinMode(AMPLIFIER, OUTPUT);
  digitalWrite(AMPLIFIER, HIGH);
#endif
  return true;
}

// Speaks in the background, so that ! works meanwhile.
void speechTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    bool ok = tts.speakJapanese(text);
    Serial.printf("%s: %s\n", ok ? "spoken" : tts.error(), tts.reading());
    speaking = false;
  }
}

void handle(const char *s) {
  float value = atof(s + 2);
  if (!*s) return;
  if (!strcmp(s, "!")) { tts.stop(); return; }
  if (speaking) { Serial.println("busy; ! stops"); return; }
  if (*s == '/') {
    bool ok = s[1] == 'v' ? tts.voice.setVolume(int(value)) : s[1] == 's' ? tts.voice.setSpeed(value)
            : s[1] == 'p' ? tts.voice.setPitch(value) : false;
    Serial.println(ok ? "ok" : "use /v 0-100, /s 0.5-2, /p 0.5-2");
    return;
  }
  strcpy(text, s);
  speaking = true;
  xTaskNotifyGive(speech);
}

void setup() {
  Serial.setRxBufferSize(2048);
  Serial.begin(115200);
  bool sound = startSpeaker(), ready = sound && tts.begin(speaker);
  if (!ready || xTaskCreate(speechTask, "speech", 4096, nullptr, 1, &speech) != pdPASS) {
    Serial.printf("Cannot start: %s\n", sound ? tts.error() : "speaker");
    speech = nullptr;
    return;
  }
  tts.voice.setVolume(VOLUME);
  while (Serial.available()) Serial.read();          // noise of a USB-UART bridge at reset
  handle("日本語を入力してください。");
}

void loop() {
  while (speech && Serial.available()) {
    int c = Serial.read();
    if (c == '\r' || c == '\n') {
      line[used] = 0;
      if (overflow) Serial.println("line too long");
      else handle(line);
      used = 0;
      overflow = false;
    } else if (c == 8 || c == 127) {                 // backspace: one whole character
      while (used && (line[--used] & 0xC0) == 0x80) {}
    } else if (used < sizeof line - 1) {
      line[used++] = char(c);
    } else {
      overflow = true;
    }
  }
  delay(5);
}

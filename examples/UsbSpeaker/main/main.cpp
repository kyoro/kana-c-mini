// Reads the Japanese typed into the serial console (UART0, 115200 baud, UTF-8) aloud on
// a USB speaker at the USB host port of a Waveshare ESP32-P4-NANO.
//
//   今日は12月24日です。   speaks the line; lines sent meanwhile are read in turn
//   !                      stops and forgets the waiting lines
//   /status  /replug  /restart
#include <cstdio>
#include "console.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "speech.h"
#include "usb_speaker.h"

extern "C" void app_main() {
  consoleBegin();
  printf("\nReset reason: %d%s\n", int(esp_reset_reason()), esp_reset_reason() == ESP_RST_BROWNOUT ? " (BROWNOUT: the supply is too weak)" : "");
  speaker::begin();
  if (!speech::begin()) { printf("Cannot start: write the dictionary with \"idf.py flash\"\n"); return; }
  printf("READY: type Japanese and press Enter\n");
  for (std::string line;;) {
    if (!consoleReadLine(line)) { printf("line too long\n"); continue; }
    if (line.empty()) continue;
    if (line == "!" || line == "！") { speech::stop(); continue; }
    if (line == "/replug") { speaker::replug(); continue; }
    if (line == "/restart") esp_restart();
    if (line == "/status") {
      speaker::printStatus();
      printf("waiting lines=%d heap=%u min=%u\n", speech::waiting(), unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
      continue;
    }
    if (!speech::enqueue(line)) printf("too many lines are waiting; not added\n");
  }
}

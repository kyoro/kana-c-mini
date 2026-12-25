#include "console.h"
#include <cstdio>
#include "driver/uart.h"
#include "driver/uart_vfs.h"

static constexpr size_t MAX_LINE = 8192;

void consoleBegin() {
  ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 32768, 0, 0, nullptr, 0));
  uart_vfs_dev_use_driver(UART_NUM_0);
  uart_flush_input(UART_NUM_0);                    // noise of the bridge at reset
  setvbuf(stdout, nullptr, _IOLBF, 512);
}

bool consoleReadLine(std::string &line) {
  static bool afterCr = false;
  line.clear();
  bool overflow = false;
  for (;;) {
    char c;
    if (uart_read_bytes(UART_NUM_0, &c, 1, portMAX_DELAY) != 1) continue;
    bool lf = c == '\n' && afterCr;
    afterCr = c == '\r';
    if (lf) continue;                              // CR LF is one end of line
    if (c == '\r' || c == '\n') {
      uart_write_bytes(UART_NUM_0, "\r\n", 2);
      return !overflow;
    }
    if (c == 8 || c == 127) {                      // backspace: one whole character
      if (line.empty()) continue;
      bool wide = line.back() & 0x80;
      while (!line.empty() && (line.back() & 0xC0) == 0x80) line.pop_back();
      if (!line.empty()) line.pop_back();
      uart_write_bytes(UART_NUM_0, wide ? "\b\b  \b\b" : "\b \b", wide ? 6 : 3);
    } else if (uint8_t(c) < 0x20 && c != '\t') {
      continue;
    } else if (line.size() < MAX_LINE) {
      line += c;
      uart_write_bytes(UART_NUM_0, &c, 1);         // echo
    } else {
      overflow = true;
    }
  }
}

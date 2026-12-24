// Playback setup for the ES8311 codec: I2S slave, 16-bit stereo frames, clocked
// from BCLK (32 per sample), so no MCLK wire is needed. Register values follow
// Espressif's es8311 driver (Apache-2.0, github.com/espressif/esp-bsp).
#pragma once
#include <Wire.h>

// Call when the I2S clock is already running. volume: 0 to 255, 191 is 0 dB.
inline bool es8311Begin(TwoWire &wire, uint8_t volume = 191, uint8_t address = 0x18) {
  auto set = [&](uint8_t reg, uint8_t value) {
    wire.beginTransmission(address);
    wire.write(reg);
    wire.write(value);
    return wire.endTransmission() == 0;
  };
  if (!set(0x00, 0x1F)) return false;     // reset; fails if there is no codec
  delay(20);
  const uint8_t setup[][2] = {
    {0x00, 0x00}, {0x00, 0x80},           // leave reset, slave, power on
    {0x01, 0xBF},                         // all clocks on, taken from BCLK
    {0x02, 0x18},                         // BCLK x 8 = 256 per sample
    {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xFF},
    {0x09, 0x0C}, {0x0A, 0x0C},           // I2S, 16 bit
    {0x0D, 0x01}, {0x0E, 0x02},           // analog power
    {0x12, 0x00}, {0x13, 0x10},           // DAC on, to the output driver
    {0x37, 0x08},                         // no equalizer
    {0x32, volume},
  };
  for (auto &r : setup) if (!set(r[0], r[1])) return false;
  return true;
}

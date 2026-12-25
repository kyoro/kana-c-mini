#include "usb_speaker.h"
#include "resampler.h"
#include <algorithm>
#include <atomic>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "soc/usb_dwc_struct.h"
#include "usb/usb_host.h"

static const char *TAG = "speaker";

namespace {
constexpr int XFERS = 6, PACKETS = 8;              // 48 ms of sound on its way to the speaker
constexpr uint32_t RING = 24000;                   // 1 s
constexpr int64_t MS = 1000;

struct Format {
  uint8_t iface = 0, alt = 0, ep = 0, channels = 0, bytes = 0, bits = 0, link = 0, sync = 0;
  uint16_t mps = 0;
  uint32_t rate = 0;
  bool setRate = false;                            // the endpoint has a sampling frequency control
};
struct Controls { uint8_t iface = 0, unit = 0; uint32_t mute = 0, volume = 0; };   // bit 0: master

// ---- Sound waiting for the USB task --------------------------------------------------
int16_t ring[RING];
uint32_t head, tail;                               // free running
SemaphoreHandle_t ringLock;
struct RingGuard {
  RingGuard() { xSemaphoreTake(ringLock, portMAX_DELAY); }
  ~RingGuard() { xSemaphoreGive(ringLock); }
};

// ---- State of the USB task ------------------------------------------------------------
usb_host_client_handle_t client;
usb_device_handle_t dev;
uint8_t newAddr;
bool gone, claimed, streaming, broken;
Format fmt;
usb_transfer_t *xfers[XFERS], *ctrl;
int inFlight;
bool ctrlBusy, ctrlDone;
uint32_t fraction;
Resampler resampler;
constexpr int MAX_VOLUMES = 8;
struct { uint16_t what; uint8_t size; int16_t value; } volumes[MAX_VOLUMES];   // mute off, volume up
int nVolumes;
uint16_t volumeUnit;
int64_t lastSent, stuckSince;

std::atomic<bool> isReady{false}, replugWanted{false}, volumeWanted{false};
std::atomic<uint32_t> sessions{0};
std::atomic<uint32_t> errors{0}, packets{0}, badPackets{0}, cycles{0};
std::atomic<int64_t> lastSound{0};                 // when the last non-empty transfer was queued

int64_t now() { return esp_timer_get_time(); }

// ---- Streaming ------------------------------------------------------------------------
void fill(usb_transfer_t *x) {
  static int16_t block[RING / 1000 * PACKETS + 8];
  const int frameBytes = fmt.channels * fmt.bytes, maxFrames = fmt.mps / frameBytes;
  int frames = 0;
  for (int p = 0; p < PACKETS; p++) {
    fraction += fmt.rate;                          // 44.1 kHz: 44 or 45 frames per ms
    int n = std::min<int>(fraction / 1000, maxFrames);
    fraction %= 1000;
    x->isoc_packet_desc[p].num_bytes = n * frameBytes;
    frames += n;
  }
  x->num_bytes = frames * frameBytes;

  // Take what this transfer can need at most; give back what was not used.
  uint32_t have, used = 0;
  {
    RingGuard g;
    have = std::min<uint32_t>(head - tail, 24 * PACKETS + 2);
    for (uint32_t i = 0; i < have; i++) block[i] = ring[(tail + i) % RING];
    uint8_t *out = x->data_buffer;
    for (int i = 0; i < frames; i++) {
      int16_t v = resampler.next([&] { return used < have ? float(block[used++]) : 0.f; });
      for (int c = 0; c < fmt.channels; c++) {
        for (int b = fmt.bytes; b > 2; b--) *out++ = 0;
        *out++ = uint8_t(v);
        *out++ = uint8_t(v >> 8);
      }
    }
    tail += used;
  }
  if (used) lastSound = now();
}

void submit(usb_transfer_t *x) {
  fill(x);
  if (usb_host_transfer_submit(x) == ESP_OK) inFlight++; else broken = true;
}

void onAudioSent(usb_transfer_t *x) {
  inFlight--;
  if (x->status == USB_TRANSFER_STATUS_COMPLETED) {
    lastSent = now();
    packets += PACKETS;
    for (int p = 0; p < PACKETS; p++) if (x->isoc_packet_desc[p].status != USB_TRANSFER_STATUS_COMPLETED) badPackets++;
  } else if (x->status != USB_TRANSFER_STATUS_NO_DEVICE) {
    if (streaming && !broken) errors++;
    broken = true;
  }
  if (streaming && !broken && !gone) submit(x);
}

// ---- Control requests, waited for in the USB task ---------------------------------------
void onControl(usb_transfer_t *) { ctrlBusy = false; ctrlDone = true; }

// Returns the number of data bytes, or -1. An unanswered request marks the device as stuck.
int control(uint8_t type, uint8_t request, uint16_t value, uint16_t index, void *data, uint16_t length) {
  if (gone || ctrlBusy) return -1;
  auto *setup = reinterpret_cast<usb_setup_packet_t *>(ctrl->data_buffer);
  setup->bmRequestType = type; setup->bRequest = request;
  setup->wValue = value; setup->wIndex = index; setup->wLength = length;
  bool in = type & 0x80;
  if (length && !in) memcpy(ctrl->data_buffer + sizeof *setup, data, length);
  ctrl->device_handle = dev;
  ctrl->bEndpointAddress = 0;
  ctrl->callback = onControl;
  ctrl->num_bytes = sizeof *setup + length;
  ctrlDone = false; ctrlBusy = true;
  if (usb_host_transfer_submit_control(client, ctrl) != ESP_OK) { ctrlBusy = false; return -1; }
  for (int64_t end = now() + 1000 * MS; !ctrlDone && now() < end;) usb_host_client_handle_events(client, 10);
  if (!ctrlDone) { ESP_LOGW(TAG, "control request %02x/%02x: no answer", type, request); return -1; }
  if (ctrl->status != USB_TRANSFER_STATUS_COMPLETED) return -1;
  int n = std::max<int>(0, ctrl->actual_num_bytes - int(sizeof *setup));
  if (in) memcpy(data, ctrl->data_buffer + sizeof *setup, std::min<int>(n, length));
  return n;
}

// ---- Descriptors --------------------------------------------------------------------------
// Lengths inside the audio descriptors are not trusted: known speakers get them wrong.
bool parse(const uint8_t *d, size_t size, Format &best, Controls &ctl) {
  int bestScore = -1;
  uint8_t cls = 0, sub = 0;
  Format f;
  bool pcm = false;
  uint32_t rates[16]; int nRates = 0; uint32_t low = 0, high = 0;
  struct { uint8_t id, source; } units[24]; int nUnits = 0;                 // audio function graph
  struct { uint8_t id, source; uint32_t mute, volume; } features[8]; int nFeatures = 0;
  struct { uint8_t source; } outputs[8]; int nOutputs = 0;
  uint8_t acIface = 0;
  auto consider = [&] {
    if (!pcm || !f.ep || !f.channels || f.channels > 8 || f.bytes < 2 || f.bytes > 4) return;
    uint32_t rate = 0; int score = -1;
    auto rateScore = [](uint32_t r) { return r == 48000 ? 50 : r == 24000 ? 40 : r == 44100 ? 30 : r > 48000 ? 20 : r >= 16000 ? 10 : 1; };
    if (!nRates && high) { rate = low <= 48000 && 48000 <= high ? 48000 : high < 48000 ? high : low; score = rateScore(rate); }
    for (int i = 0; i < nRates; i++) if (rateScore(rates[i]) > score) { rate = rates[i]; score = rateScore(rate); }
    if (rate < 8000 || rate > 192000 || (rate + 999) / 1000 * f.channels * f.bytes > f.mps) return;
    score += (f.bytes == 2 ? 200 : 0) + (f.channels == 2 ? 100 : f.channels == 1 ? 80 : 0);
    if (score > bestScore) { bestScore = score; best = f; best.rate = rate; best.setRate = f.setRate && (nRates != 1); }
  };
  for (size_t i = 0; i + 2 <= size && d[i] >= 2 && i + d[i] <= size; i += d[i]) {
    const uint8_t *p = d + i; uint8_t n = p[0], type = p[1];
    if (type == USB_B_DESCRIPTOR_TYPE_INTERFACE && n >= 9) {
      consider();
      f = Format(); pcm = false; nRates = 0; low = high = 0;
      cls = p[5]; sub = p[6];
      f.iface = p[2]; f.alt = p[3];
      if (cls == 1 && p[7] >= 0x20) { ESP_LOGW(TAG, "audio class 2.0 or later is not supported"); cls = 0; }
      if (cls == 1 && sub == 1) acIface = p[2];
    } else if (cls == 1 && sub == 1 && type == 0x24 && n >= 6) {              // audio control
      auto unit = [&](uint8_t id, uint8_t source) { if (nUnits < 24) units[nUnits++] = {id, source}; };
      switch (p[2]) {
      case 2: unit(p[3], 0); break;                                         // input terminal
      case 3: if (n >= 9 && nOutputs < 8 && (p[4] | p[5] << 8) != 0x0101) outputs[nOutputs++] = {p[7]}; break;
      case 4: case 5: if (n >= 6) unit(p[3], p[5]); break;                  // mixer, selector: first input
      case 6: if (n >= 7 && p[5] && nFeatures < 8) {                        // feature
        unit(p[3], p[4]);
        auto &u = features[nFeatures++]; u = {p[3], p[4], 0, 0};
        for (int c = 0; 6 + (c + 1) * p[5] < n && c < 32; c++) {
          if (p[6 + c * p[5]] & 1) u.mute |= 1u << c;
          if (p[6 + c * p[5]] & 2) u.volume |= 1u << c;
        }
      } break;
      }
    } else if (cls == 1 && sub == 2 && type == 0x24) {                        // audio streaming
      if (p[2] == 1 && n >= 7) { f.link = p[3]; pcm = (p[5] | p[6] << 8) == 1; }
      if (p[2] == 2 && n >= 8 && p[3] == 1) {
        f.channels = p[4]; f.bytes = p[5]; f.bits = p[6];
        auto at = [&](int k) { return uint32_t(p[k] | p[k + 1] << 8 | p[k + 2] << 16); };
        if (!p[7]) { if (n >= 14) { low = at(8); high = at(11); } }
        else for (int k = 0; k < p[7] && k < 16 && 8 + k * 3 + 3 <= n; k++) rates[nRates++] = at(8 + k * 3);
      }
    } else if (cls == 1 && sub == 2 && type == USB_B_DESCRIPTOR_TYPE_ENDPOINT && n >= 7) {
      if (!(p[2] & 0x80) && (p[3] & 3) == 1 && !f.ep) { f.ep = p[2]; f.sync = p[3] >> 2 & 3; f.mps = (p[4] | p[5] << 8) & 0x7FF; }
    } else if (cls == 1 && sub == 2 && type == 0x25 && n >= 4 && p[2] == 1) {
      f.setRate = p[3] & 1;
    }
  }
  consider();
  if (bestScore < 0) return false;
  // The feature unit on the way from this stream to an output terminal.
  for (int o = 0; o < nOutputs && !ctl.unit; o++) {
    Controls found;
    uint8_t id = outputs[o].source;
    for (int hop = 0; hop < 12 && id; hop++) {
      if (id == best.link) { ctl = found; ctl.iface = acIface; break; }
      for (int k = 0; k < nFeatures; k++) if (features[k].id == id && !found.unit) { found.unit = id; found.mute = features[k].mute; found.volume = features[k].volume; }
      uint8_t source = 0;
      for (int k = 0; k < nUnits; k++) if (units[k].id == id) source = units[k].source;
      id = source;
    }
  }
  return true;
}

// ---- Opening and closing --------------------------------------------------------------------
// Sets the maximum the speaker itself reports. Do not replace it with 0 dB or 0x7FFF: the
// speaker 1908:2220 counts from 0x8000 (silent) to 0x80F0 (loudest) and is silent at both.
// What it answers to GET_CUR is not its real volume, so this is not checked either.
void prepareVolume(const Controls &c, bool jieli) {
  nVolumes = 0;
  volumeUnit = c.unit << 8 | c.iface;
  if (!c.unit) { ESP_LOGI(TAG, "no volume control; it plays at its own level"); return; }
  // Only the master mute if there is one: some speakers hang on the others.
  if (c.mute) volumes[nVolumes++] = {uint16_t(0x0100 | __builtin_ctz(c.mute)), 1, 0};
  if (jieli) { ESP_LOGI(TAG, "volume requests skipped for this speaker"); return; }
  for (int ch = 0; ch < 32 && nVolumes < MAX_VOLUMES && !gone; ch++) if (c.volume >> ch & 1) {
    int16_t top = 0;
    if (control(0xA1, 0x83, 0x0200 | ch, volumeUnit, &top, 2) != 2) { ESP_LOGW(TAG, "volume range of channel %d: refused", ch); continue; }
    volumes[nVolumes++] = {uint16_t(0x0200 | ch), 2, top};
    ESP_LOGI(TAG, "volume of channel %d: maximum is %04x", ch, uint16_t(top));
  }
}

void fullVolume() {
  for (int i = 0; i < nVolumes && !gone; i++)
    if (control(0x21, 0x01, volumes[i].what, volumeUnit, &volumes[i].value, volumes[i].size) < 0)
      ESP_LOGW(TAG, "volume request %04x refused", volumes[i].what);
}

void open(uint8_t addr) {
  if (usb_host_device_open(client, addr, &dev) != ESP_OK) { dev = nullptr; return; }
  gone = broken = false;
  const usb_device_desc_t *dd = nullptr;
  const usb_config_desc_t *cd = nullptr;
  usb_device_info_t info = {};
  usb_host_device_info(dev, &info);
  if (usb_host_get_device_descriptor(dev, &dd) != ESP_OK || usb_host_get_active_config_descriptor(dev, &cd) != ESP_OK || !cd) { broken = true; return; }
  ESP_LOGI(TAG, "USB device %04x:%04x, %s speed", dd->idVendor, dd->idProduct,
           info.speed == USB_SPEED_HIGH ? "high" : info.speed == USB_SPEED_FULL ? "full" : "low");
  Controls ctl;
  fmt = Format();
  if (!parse(reinterpret_cast<const uint8_t *>(cd), cd->wTotalLength, fmt, ctl)) {
    ESP_LOGW(TAG, "it is not a speaker this program can use");
    return;                                        // stays open until unplugged
  }
  static const char *const sync[] = {"no sync", "asynchronous", "adaptive", "synchronous"};
  ESP_LOGI(TAG, "USB speaker detected: %" PRIu32 " Hz, %u ch, %u bit, interface %u alt %u, endpoint %02x (%s), %u bytes",
           fmt.rate, fmt.channels, fmt.bits, fmt.iface, fmt.alt, fmt.ep, sync[fmt.sync], fmt.mps);
  bool jieli = dd->idVendor == 0x4C4A && dd->idProduct == 0x4155;
  if (usb_host_interface_claim(client, dev, fmt.iface, fmt.alt) != ESP_OK) { ESP_LOGE(TAG, "cannot claim the interface"); broken = true; return; }
  claimed = true;
  if (control(0x01, 0x0B, fmt.alt, fmt.iface, nullptr, 0) < 0) { ESP_LOGE(TAG, "cannot select the stream"); broken = true; return; }
  if (fmt.setRate && !jieli) {
    uint8_t r[3] = {uint8_t(fmt.rate), uint8_t(fmt.rate >> 8), uint8_t(fmt.rate >> 16)};
    if (control(0x22, 0x01, 0x0100, fmt.ep, r, 3) < 0) ESP_LOGW(TAG, "sampling frequency request refused");
  }
  for (auto &x : xfers) {
    if (usb_host_transfer_alloc(fmt.mps * PACKETS, PACKETS, &x) != ESP_OK) { ESP_LOGE(TAG, "out of memory"); broken = true; return; }
    x->device_handle = dev;
    x->bEndpointAddress = fmt.ep;
    x->callback = onAudioSent;
  }
  resampler.begin(fmt.rate);
  fraction = 0;
  streaming = true;
  lastSent = now();
  for (auto x : xfers) if (!broken) submit(x);
  prepareVolume(ctl, jieli);
  fullVolume();
  if (gone || ctrlBusy) { broken = true; return; }
  { RingGuard g; tail = head; }
  sessions++;
  isReady = true;
  ESP_LOGI(TAG, "USB speaker ready");
}

void close() {
  bool was = isReady.exchange(false);
  streaming = false;
  if (claimed && inFlight && !gone) { usb_host_endpoint_halt(dev, fmt.ep); usb_host_endpoint_flush(dev, fmt.ep); }
  for (int64_t end = now() + 2000 * MS; (inFlight || ctrlBusy) && now() < end;) usb_host_client_handle_events(client, 10);
  if (inFlight || ctrlBusy) {
    // Nothing else gets these transfers back.
    ESP_LOGE(TAG, "transfers do not return, restarting");
    esp_restart();
  }
  for (auto &x : xfers) { if (x) usb_host_transfer_free(x); x = nullptr; }
  if (claimed) usb_host_interface_release(client, dev, fmt.iface);
  claimed = false;
  usb_host_device_close(client, dev);
  dev = nullptr;
  gone = broken = false;
  if (was) ESP_LOGW(TAG, "USB speaker disconnected");
}

// Like pulling the plug and putting it back. Never while a device is being enumerated.
void powerCycle(const char *why) {
  ESP_LOGW(TAG, "reconnecting: %s", why);
  cycles++;
  usb_host_lib_set_root_port_power(false);
  if (dev) {
    for (int64_t end = now() + 1000 * MS; !gone && now() < end;) usb_host_client_handle_events(client, 10);
    close();
  }
  for (int64_t end = now() + 700 * MS; now() < end;) usb_host_client_handle_events(client, 10);
  usb_host_lib_set_root_port_power(true);
  lastSent = now(); stuckSince = 0;
}

// An endpoint halted by a transfer error is cleared and started again.
void resume() {
  for (int64_t end = now() + 500 * MS; inFlight && !gone && now() < end;) usb_host_client_handle_events(client, 5);
  if (gone) return;
  usb_host_endpoint_halt(dev, fmt.ep);
  usb_host_endpoint_flush(dev, fmt.ep);
  for (int64_t end = now() + 100 * MS; inFlight && now() < end;) usb_host_client_handle_events(client, 5);
  if (inFlight || usb_host_endpoint_clear(dev, fmt.ep) != ESP_OK) return;       // stays broken
  broken = false;
  for (auto x : xfers) if (!broken) submit(x);
}

void onClientEvent(const usb_host_client_event_msg_t *m, void *) {
  if (m->event == USB_HOST_CLIENT_EVENT_NEW_DEV) newAddr = m->new_dev.address;
  else if (m->event == USB_HOST_CLIENT_EVENT_DEV_GONE && m->dev_gone.dev_hdl == dev) { gone = true; isReady = false; }
}

void speakerTask(void *) {
  int failures = 0;
  int64_t firstFailure = 0;
  for (;;) {
    usb_host_client_handle_events(client, 20);
    if (dev && gone) { close(); continue; }
    if (newAddr && !dev) {
      uint8_t a = newAddr;
      newAddr = 0;
      open(a);
      if (dev && broken && !gone && !isReady) { close(); powerCycle("the speaker did not start"); }
      continue;
    }
    if (replugWanted.exchange(false)) { powerCycle("requested"); continue; }
    if (streaming && !gone) {
      if (broken) {
        if (now() - firstFailure > 5000 * MS) { failures = 0; firstFailure = now(); }
        if (++failures <= 20) resume();
        if (broken && !gone) { failures = 0; powerCycle("the stream failed"); }
      } else if (now() - lastSent > 500 * MS) powerCycle("the stream stopped");
      else if (volumeWanted.exchange(false)) {
        fullVolume();
        if (ctrlBusy && !gone) powerCycle("the speaker does not answer");
      }
      continue;
    }
    // Something is plugged in, but the enumeration failed. The host library does not try again.
    if (!dev && USB_DWC_HS.hprt_reg.prtconnsts) {
      usb_host_lib_info_t li = {};
      usb_host_lib_info(&li);
      if (!stuckSince) stuckSince = now();
      else if (now() - stuckSince > (li.num_devices ? 10000 : 3000) * MS) powerCycle("the device was not recognized");
    } else stuckSince = 0;
  }
}

void hostTask(void *) {
  for (;;) {
    uint32_t flags;
    usb_host_lib_handle_events(portMAX_DELAY, &flags);
  }
}
}

namespace speaker {
void begin() {
  ringLock = xSemaphoreCreateMutex();
  usb_host_config_t host = {};
  host.intr_flags = ESP_INTR_FLAG_LOWMED;
  ESP_ERROR_CHECK(usb_host_install(&host));
  usb_host_client_config_t cc = {};
  cc.max_num_event_msg = 8;
  cc.async.client_event_callback = onClientEvent;
  ESP_ERROR_CHECK(usb_host_client_register(&cc, &client));
  ESP_ERROR_CHECK(usb_host_transfer_alloc(sizeof(usb_setup_packet_t) + 64, 0, &ctrl));
  xTaskCreatePinnedToCore(hostTask, "usb_host", 4096, nullptr, 20, nullptr, 0);
  xTaskCreatePinnedToCore(speakerTask, "usb_speaker", 6144, nullptr, 19, nullptr, 0);
}

bool ready() { return isReady; }
uint32_t session() { return sessions; }

bool write(const int16_t *pcm, size_t n, uint32_t wait_ms) {
  for (int64_t end = now() + wait_ms * MS;;) {
    if (!isReady) return false;
    {
      RingGuard g;
      if (RING - (head - tail) >= n) {
        for (size_t i = 0; i < n; i++) ring[(head + i) % RING] = pcm[i];
        head += n;
        return true;
      }
    }
    if (now() > end) return false;
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void discard() { RingGuard g; tail = head; }

bool idle() {
  { RingGuard g; if (head != tail) return false; }
  return now() - lastSound > (XFERS * PACKETS + 20) * MS;
}

void fullVolume() { volumeWanted = true; }
void replug() { replugWanted = true; }

void printStatus() {
  usb_host_lib_info_t li = {};
  usb_host_lib_info(&li);
  usb_dwc_hprt_reg_t port;
  port.val = USB_DWC_HS.hprt_reg.val;
  printf("USB port: conn=%u ena=%u line=%u devs=%d | ready=%d session=%" PRIu32 " packets=%" PRIu32 " bad=%" PRIu32 " errors=%" PRIu32 " reconnects=%" PRIu32 "\n",
         unsigned(port.prtconnsts), unsigned(port.prtena), unsigned(port.prtlnsts), li.num_devices, int(isReady), sessions.load(),
         packets.load(), badPackets.load(), errors.load(), cycles.load());
}
}

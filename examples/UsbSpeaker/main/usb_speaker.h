// USB Audio Class 1.0 speaker on the USB host port. Finds the speaker, sets it to full
// volume, keeps its stream running (silence when there is nothing to play) and starts
// over when it is unplugged, stalls or fails.
#pragma once
#include <cstddef>
#include <cstdint>

namespace speaker {
void begin();
bool ready();
// Changes whenever a speaker becomes ready: sound queued under an older one was lost.
uint32_t session();
// Queues 24 kHz mono PCM. Waits for space, at most wait_ms. False if it does not fit in
// time or no speaker is ready.
bool write(const int16_t *pcm, size_t samples, uint32_t wait_ms);
void discard();                    // drop queued sound
bool idle();                       // everything queued has been played
void fullVolume();                 // again, in case its buttons were used
void replug();                     // disconnect and reconnect by software
void printStatus();
}

// Japanese text with kanji to sound, on the speaker of usb_speaker.h.
#pragma once
#include <string>

namespace speech {
bool begin();                       // false: the dictionary is missing
bool enqueue(std::string line);     // spoken in order; false: too many are waiting
void stop();                        // ends the current line and drops the waiting ones
int waiting();
}

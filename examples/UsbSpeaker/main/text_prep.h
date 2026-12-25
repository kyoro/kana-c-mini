// Makes arbitrary UTF-8 input readable for Kana-C Mini and Koyori. Without this, a
// single emoji or rare character would silence the whole line.
#pragma once
#include <string>
#include <vector>

// Replaces characters the synthesizer cannot take with an equivalent (髙 -> 高, ㎏ -> kg)
// or else a pause. Those without an equivalent are added to left_out, to be reported.
std::string normalizeText(const std::string &utf8, std::string &left_out);

// Sentences, short enough for one kana_convert() call each.
std::vector<std::string> splitSentences(const std::string &normalized);

// Removes the kanji that are still there after the conversion and adds them to left_out.
void dropUnreadable(std::string &kana, std::string &left_out);

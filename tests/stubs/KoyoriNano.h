// Stand-in for the parts of Koyori-TTS Nano v2.0.1's API that KanaKoyori uses,
// written for tests. It speaks nothing; it records what it was asked to say.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace koyori { using Sink = bool (*)(const int16_t *, int); }
class KoyoriOutput {
public:
  virtual bool write(const int16_t *, size_t) = 0;
  virtual ~KoyoriOutput() = default;
};
class KoyoriNano {
public:
  bool begin(KoyoriOutput &) { return true; }
  bool begin(koyori::Sink f) { return f != nullptr; }
  bool prepare(const char *text) {
    std::string s = text;
    pending.clear();
    if (s.find_first_not_of("。、！？\n") == std::string::npos) return fail("no speech");
    if (s.find("@") != std::string::npos) return fail("unsupported @");
    if (s.size() > 90) return fail("over 64 phones; split the sentence");
    pending = s; message.clear();
    return true;
  }
  bool play() {
    if (pending.empty()) return fail("no prepared speech");
    said.push_back(pending);
    if (onPlay) onPlay();
    return true;
  }
  void stop() {}
  const char *error() const { return message.c_str(); }
  std::vector<std::string> said;
  void (*onPlay)() = nullptr;
private:
  bool fail(const char *m) { message = m; return false; }
  std::string pending, message;
};

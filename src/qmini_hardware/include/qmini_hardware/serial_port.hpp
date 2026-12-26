#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace qmini_hardware {

// Linux termios2 supports arbitrary baud rates, including CRSF's 420000.
class SerialPort {
public:
  SerialPort(const std::string &path, int baud);
  ~SerialPort();

  template <class Decoder>
  void read_pending(Decoder &decoder) {
    uint8_t data[1024];
    // Bound work per poll even when the device is continuously streaming.
    for (int i = 0; i < 8; ++i) {
      const auto count = read_some(data, sizeof(data));
      if (count == 0) return;
      decoder.feed(data, count);
    }
  }

private:
  std::size_t read_some(uint8_t *data, std::size_t capacity);
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace qmini_hardware

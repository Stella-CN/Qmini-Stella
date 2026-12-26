#pragma once

#include "qmini_hardware/crsf.hpp"

#include <memory>
#include <string>

namespace qmini_hardware {

// Linux termios2 supports arbitrary baud rates, including CRSF's 420000.
class SerialPort {
public:
  SerialPort(const std::string &path, int baud);
  ~SerialPort();
  void read_pending(CrsfDecoder &decoder);

private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace qmini_hardware

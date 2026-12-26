#include "qmini_hardware/serial_port.hpp"

#include <asm/termbits.h>
#include <cerrno>
#include <cmath>
#include <fcntl.h>
#include <stdexcept>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <system_error>
#include <unistd.h>

namespace qmini_hardware {
namespace {
void check(int result, const std::string &operation) {
  if (result < 0) throw std::system_error(errno, std::generic_category(), operation);
}
}  // namespace

struct SerialPort::State {
  int fd = -1;
  termios2 saved{};
  bool configured = false;

  ~State() {
    if (configured) ioctl(fd, TCSETS2, &saved);
    if (fd >= 0) close(fd);
  }
};

SerialPort::SerialPort(const std::string &path, int baud) : state_(std::make_unique<State>()) {
  if (baud <= 0) throw std::invalid_argument("baud_rate must be positive");
  const int fd = state_->fd = open(path.c_str(), O_RDONLY | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
  check(fd, path);
  check(flock(fd, LOCK_EX | LOCK_NB), "lock UART");
  check(ioctl(fd, TCGETS2, &state_->saved), "TCGETS2");

  auto settings = state_->saved;
  settings.c_iflag = settings.c_oflag = settings.c_lflag = 0;
  settings.c_cflag = BOTHER | CLOCAL | CREAD | CS8;
  settings.c_ispeed = settings.c_ospeed = baud;
  settings.c_cc[VMIN] = 1;
  settings.c_cc[VTIME] = 0;
  check(ioctl(fd, TCSETS2, &settings), "TCSETS2");
  state_->configured = true;
  check(ioctl(fd, TCGETS2, &settings), "read UART settings");
  // USB bridges report the closest hardware divisor (CP2102N: 115200 -> 115384).
  if (std::abs(static_cast<double>(settings.c_ispeed) - baud) > baud * 0.01) {
    throw std::runtime_error("UART requested " + std::to_string(baud) + " baud, got " +
                             std::to_string(settings.c_ispeed));
  }
}

SerialPort::~SerialPort() = default;

std::size_t SerialPort::read_some(uint8_t *data, std::size_t capacity) {
  const auto count = read(state_->fd, data, capacity);
  if (count < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
  check(static_cast<int>(count), "read UART");
  if (count == 0) throw std::runtime_error("UART disconnected");
  return static_cast<std::size_t>(count);
}

}  // namespace qmini_hardware

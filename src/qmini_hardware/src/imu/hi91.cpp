#include "qmini_hardware/hi91.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace qmini_hardware {
namespace {
// HiPNUC HI91: https://download.hipnuc.com/products/imu/cum/serial.html
constexpr uint8_t kSync = 0x5a;
constexpr uint8_t kSaturated = (1u << 5) | (1u << 6);
constexpr uint8_t kAttitudeUnconverged = 1u << 7;

uint16_t crc16(uint16_t crc, const uint8_t *data, std::size_t length) {
  // CRC-16/XMODEM covers sync, length and payload, skipping the CRC field.
  for (std::size_t i = 0; i < length; ++i) {
    crc ^= uint16_t(data[i]) << 8;
    for (int bit = 0; bit < 8; ++bit) {
      crc = static_cast<uint16_t>((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
  }
  return crc;
}

double read_float(const uint8_t *p) {
  // Unaligned little-endian IEEE 754 fields.
  const uint32_t bits = uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
                        (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
  float value;
  static_assert(sizeof(value) == sizeof(bits));
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

bool decode(const uint8_t *payload, ImuSample &sample) {
  const uint8_t status = payload[1];  // low byte of MAIN_STATUS
  if (status & kSaturated) return false;

  bool all_zero = true;
  for (int i = 0; i < 3; ++i) {
    // The HI91 wire format specifies 1 G = 9.8 m/s².
    const double a = read_float(payload + 12 + 4 * i) * 9.8;
    const double w = read_float(payload + 24 + 4 * i) * (3.141592653589793 / 180.0);
    if (!std::isfinite(a) || !std::isfinite(w)) return false;
    sample.acceleration[i] = a;
    sample.angular_velocity[i] = w;
    all_zero = all_zero && a == 0 && w == 0;
  }

  double norm2 = 0.0;
  for (int i = 0; i < 4; ++i) {
    const double q = read_float(payload + 60 + 4 * i);
    sample.quaternion[i] = q;
    norm2 += q * q;
  }
  if (all_zero && norm2 == 0) return false;  // empty power-on sample
  sample.has_orientation = !(status & kAttitudeUnconverged) && std::isfinite(norm2) && norm2 > 0;
  if (sample.has_orientation) {
    const double norm = std::sqrt(norm2);
    for (double &q : sample.quaternion) q /= norm;
  } else {
    sample.quaternion = {1, 0, 0, 0};
  }
  return true;
}
}  // namespace

void Hi91Decoder::feed(const uint8_t *data, std::size_t size) {
  for (std::size_t i = 0; i < size; ++i) {
    if (!used_ && data[i] != kSync) continue;
    buffer_[used_++] = data[i];
    if (used_ < buffer_.size()) continue;
    const auto *p = buffer_.data();
    if (p[1] == 0xa5 && p[2] == 76 && p[3] == 0 && p[6] == 0x91) {
      const uint16_t expected = p[4] | (uint16_t(p[5]) << 8);
      if (crc16(crc16(0, p, 4), p + 6, 76) == expected) {
        used_ = 0;
        ImuSample sample;
        if (decode(p + 6, sample)) on_sample_(sample);
        continue;
      }
      ++crc_errors;
    }
    // A truncated or damaged frame may contain the start of the next one.
    const auto next = std::find(buffer_.begin() + 1, buffer_.end(), kSync);
    used_ = static_cast<std::size_t>(buffer_.end() - next);
    std::copy(next, buffer_.end(), buffer_.begin());
  }
}
}  // namespace qmini_hardware

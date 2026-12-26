#include "qmini_hardware/crsf.hpp"

#include <algorithm>
#include <cstring>

namespace qmini_hardware {
namespace {
constexpr uint8_t kRc = 0x16;
constexpr uint8_t kLink = 0x14;

uint8_t crc8(const uint8_t *data, std::size_t count) {
  uint8_t crc = 0;
  for (std::size_t i = 0; i < count; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) {
      crc = static_cast<uint8_t>((crc << 1) ^ ((crc & 0x80) ? 0xd5 : 0));
    }
  }
  return crc;
}
}  // namespace

float normalize_channel(uint16_t raw) {
  // ExpressLRS nominal minimum, center and maximum are 172, 992 and 1811.
  return std::clamp((static_cast<int>(raw) - 992) / (raw < 992 ? 820.0f : 819.0f),
                    -1.0f, 1.0f);
}

void CrsfDecoder::feed(const uint8_t *data, std::size_t size) {
  bytes += size;
  for (std::size_t i = 0; i < size; ++i) {
    buffer_[used_++] = data[i];
    parse();
  }
}

void CrsfDecoder::parse() {
  // Search past incomplete candidates so a truncated frame cannot hide a new one.
  std::size_t keep = used_;
  for (std::size_t i = 0; i < used_; ++i) {
    const auto *p = buffer_.data() + i;
    if (p[0] != 0xc8 && p[0] != 0x00) continue;
    const auto available = used_ - i;
    if (available >= 2 && (p[1] < 2 || p[1] > 62)) continue;
    if (available >= 3 && !((p[2] == kRc && p[1] >= 24) ||
                            (p[2] == kLink && p[1] >= 12))) continue;
    if (available < 3 || available < std::size_t(p[1]) + 2) {
      keep = std::min(keep, i);
      continue;
    }
    if (available > std::size_t(p[1]) + 2) continue;  // Already checked this candidate.
    // Length counts type, payload and CRC. The sync and length are not protected.
    if (crc8(p + 2, p[1] - 1) != p[p[1] + 1]) {
      ++crc_errors;
      continue;
    }
    const auto *payload = p + 3;
    if (p[2] == kRc) {
      uint32_t bits = 0;
      int remaining = 0;
      for (auto &channel : channels) {
        while (remaining < 11) {
          bits |= uint32_t(*payload++) << remaining;
          remaining += 8;
        }
        channel = bits & 0x7ff;
        bits >>= 11;
        remaining -= 11;
      }
      ++rc_frames;
    } else {
      rssi_dbm = -int(payload[0]);
      link_quality = payload[2];
      snr_db = static_cast<int8_t>(payload[3]);
      ++link_frames;
    }
    used_ = 0;
    return;
  }
  if (keep != 0) {
    used_ -= keep;
    std::memmove(buffer_.data(), buffer_.data() + keep, used_);
  }
}

}  // namespace qmini_hardware

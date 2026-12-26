#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace qmini_hardware {

float normalize_channel(uint16_t raw);

// A read may contain partial frames, several RC updates, or unrelated telemetry.
// Keep the newest sample, but count every valid frame.
class CrsfDecoder {
public:
  void feed(const uint8_t *data, std::size_t size);

  std::array<uint16_t, 16> channels{};
  uint64_t bytes = 0;
  uint64_t rc_frames = 0;
  uint64_t link_frames = 0;
  uint64_t crc_errors = 0;
  int rssi_dbm = 0;
  int link_quality = 0;
  int snr_db = 0;

private:
  std::array<uint8_t, 64> buffer_{};
  std::size_t used_ = 0;
  void parse();
};

}  // namespace qmini_hardware

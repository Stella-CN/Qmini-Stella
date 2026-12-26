#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>

namespace qmini_hardware {

struct ImuSample {
  std::array<double, 3> acceleration;      // m/s², including gravity
  std::array<double, 3> angular_velocity;  // rad/s
  std::array<double, 4> quaternion;        // WXYZ, body to reference frame
  bool has_orientation;
};

class Hi91Decoder {
public:
  using OnSample = std::function<void(const ImuSample &)>;
  explicit Hi91Decoder(OnSample on_sample) : on_sample_(std::move(on_sample)) {}

  // Deliver every complete sample, including multiple frames in one USB read.
  void feed(const uint8_t *data, std::size_t size);

  uint64_t crc_errors = 0;

private:
  OnSample on_sample_;
  std::array<uint8_t, 82> buffer_{};
  std::size_t used_ = 0;
};

}  // namespace qmini_hardware

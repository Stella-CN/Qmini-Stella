#include "qmini_hardware/hi91.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace {
// HI13R2-USB-000 capture on the Jetson. Test CRCs are independent of the decoder.
using Frame = std::array<uint8_t, 82>;
constexpr Frame frame{
    0x5a, 0xa5, 0x4c, 0x00, 0x88, 0x02, 0x91, 0x00, 0x1a, 0x1b, 0x00, 0x00, 0x00, 0x00,
    0x32, 0x0e, 0x5b, 0x00, 0x6a, 0x7a, 0x1c, 0xbf, 0x06, 0xac, 0x1f, 0x3f, 0xde, 0xd5,
    0xf9, 0x3e, 0xad, 0x95, 0x30, 0xbe, 0x9d, 0xeb, 0xb5, 0x3d, 0x3b, 0xdc, 0x72, 0xbd,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5a, 0x63,
    0x4d, 0x42, 0xfe, 0x7c, 0x1a, 0x42, 0xec, 0xe8, 0x46, 0x42, 0x3b, 0x24, 0x36, 0x3f,
    0xac, 0xbf, 0xc9, 0x3d, 0x5e, 0x19, 0xfe, 0x3e, 0xbb, 0xa9, 0xf9, 0x3e};

void check(bool ok, const char *reason) {
  if (!ok) {
    std::cerr << "HI91 test failed: " << reason << '\n';
    std::exit(EXIT_FAILURE);
  }
}

bool close(double actual, double expected) { return std::abs(actual - expected) < 1e-6; }
}  // namespace

int main() {
  using namespace qmini_hardware;
  std::vector<ImuSample> samples;
  Hi91Decoder decoder([&](const ImuSample &s) { samples.push_back(s); });
  for (std::size_t i = 1; i < frame.size(); ++i) {
    samples.clear();
    decoder.feed(frame.data(), i);
    check(samples.empty(), "incomplete frame accepted");
    decoder.feed(frame.data() + i, frame.size() - i);
    check(samples.size() == 1, "split frame lost");
  }
  const auto &s = samples.front();
  check(close(s.acceleration[0], -5.9901803) && close(s.acceleration[1], 6.1124425) &&
        close(s.acceleration[2], 4.7820061), "acceleration axes or units");
  check(close(s.angular_velocity[0], -0.00300975) && close(s.angular_velocity[1], 0.00155035) &&
        close(s.angular_velocity[2], -0.00103484), "angular velocity axes or units");
  check(s.has_orientation && close(s.quaternion[0], 0.7114903) && close(s.quaternion[1], 0.0985101) &&
        close(s.quaternion[2], 0.4962873) && close(s.quaternion[3], 0.4876231), "WXYZ order");

  samples.clear();
  auto bad = frame;
  bad[20] ^= 1;
  decoder.feed(bad.data(), bad.size());
  check(samples.empty() && decoder.crc_errors == 1, "bad CRC");
  std::vector<uint8_t> stream{0x5a, 0x5a, 0xa5, 0xff, 0xff};
  stream.insert(stream.end(), frame.begin(), frame.begin() + 30);
  stream.insert(stream.end(), frame.begin(), frame.end());
  stream.insert(stream.end(), frame.begin(), frame.end());
  decoder.feed(stream.data(), stream.size());
  check(samples.size() == 2, "noise, truncation or consecutive frames");

  samples.clear();
  auto feed = [&](Frame f, uint16_t crc) {
    f[4] = crc & 0xff;
    f[5] = crc >> 8;
    decoder.feed(f.data(), f.size());
  };
  auto empty = frame;
  std::fill(empty.begin() + 7, empty.end(), 0);
  feed(empty, 0xf8a2);
  auto saturated = frame;
  saturated[7] = 0x20;
  feed(saturated, 0x96b7);
  auto invalid = frame;
  invalid[18] = invalid[19] = 0;
  invalid[20] = 0xc0;
  invalid[21] = 0x7f;  // NaN
  feed(invalid, 0x0227);
  check(samples.empty(), "empty, saturated or non-finite sample accepted");
  auto settling = frame;
  settling[7] = 0x80;
  feed(settling, 0x7236);
  auto zero_quat = frame;
  std::fill(zero_quat.begin() + 66, zero_quat.end(), 0);
  feed(zero_quat, 0x2d07);
  check(samples.size() == 2 && !samples[0].has_orientation && !samples[1].has_orientation,
        "unavailable attitude should preserve the inertial measurements");
}

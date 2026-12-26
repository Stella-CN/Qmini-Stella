#include "qmini_hardware/crsf.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace {
// Synthetic wire vectors with precomputed CRCs, independent of the decoder.
constexpr std::array<uint8_t, 26> rc{
    0xc8, 0x18, 0x16,
    0xac, 0x00, 0xdf, 0xc4, 0x61, 0xc9, 0x0a, 0xf0, 0x4d, 0x1c, 0x96,
    0xac, 0x00, 0xdf, 0xc4, 0x61, 0xc9, 0x0a, 0xf0, 0x4d, 0x1c, 0x96, 0x58};
constexpr std::array<uint8_t, 14> stats{
    0xc8, 0x0c, 0x14, 0x40, 0x4b, 0x62, 0xfd, 0x00, 0x07, 0x03, 0x43, 0x5b, 0x02, 0x4a};
constexpr std::array<uint16_t, 16> expected{
    172, 992, 1811, 1200, 172, 992, 1811, 1200,
    172, 992, 1811, 1200, 172, 992, 1811, 1200};

void check(bool ok, const char *message) {
    if (!ok) {
        std::cerr << "CRSF test failed: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}  // namespace

int main() {
    using qmini_hardware::CrsfDecoder;
    using qmini_hardware::normalize_channel;

    for (std::size_t split = 1; split < rc.size(); ++split) {
        CrsfDecoder decoder;
        decoder.feed(rc.data(), split);
        check(decoder.rc_frames == 0, "incomplete frame accepted");
        decoder.feed(rc.data() + split, rc.size() - split);
        check(decoder.rc_frames == 1 && decoder.channels == expected, "split RC frame");
    }
    check(std::abs(normalize_channel(172) + 1.0f) < 0.002f &&
          normalize_channel(992) == 0.0f &&
          std::abs(normalize_channel(1811) - 1.0f) < 0.002f, "channel normalization");

    CrsfDecoder decoder;
    decoder.feed(stats.data(), stats.size());
    check(decoder.link_frames == 1 && decoder.rc_frames == 0, "link stats counted as RC");
    check(decoder.rssi_dbm == -64 && decoder.link_quality == 98 && decoder.snr_db == -3,
          "link statistics or signed SNR");

    // Noise, invalid lengths, then two complete frames in one read.
    std::vector<uint8_t> stream{0xaa, 0xc8, 0x01, 0xc8, 0x3f, 0x55};
    stream.insert(stream.end(), rc.begin(), rc.end());
    stream.insert(stream.end(), stats.begin(), stats.end());
    decoder.feed(stream.data(), stream.size());
    check(decoder.rc_frames == 1 && decoder.channels == expected && decoder.link_frames == 2,
          "resynchronization after invalid lengths or concatenated frames");

    auto corrupt = rc;
    corrupt[3] ^= 1;
    decoder.feed(corrupt.data(), corrupt.size());
    check(decoder.crc_errors > 0 && decoder.rc_frames == 1 && decoder.channels == expected,
          "corrupt payload modified the last good sample");

    // A truncated frame must not swallow the following extended ELRS frame.
    decoder.feed(rc.data(), 8);
    std::vector<uint8_t> extended(rc.begin(), rc.end() - 1);
    extended[1] = 0x19;
    extended.insert(extended.end(), {0x02, 0x99});
    decoder.feed(extended.data(), extended.size());
    check(decoder.rc_frames == 2 && decoder.channels == expected,
          "recovery after truncation or extra status byte");
}

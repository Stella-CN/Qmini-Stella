#include "qmini_hardware/crsf.hpp"
#include "qmini_hardware/serial_port.hpp"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <iostream>
#include <thread>

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace {
volatile std::sig_atomic_t stopped = 0;
void stop(int) { stopped = 1; }
}  // namespace

int main(int argc, char **argv) try {
  if (argc != 4) {
    std::cerr << "Usage: crsf_probe DEVICE BAUD SECONDS\n";
    return 1;
  }
  const int baud = std::stoi(argv[2]);
  const int seconds = std::stoi(argv[3]);
  if (seconds < 1 || seconds > 3600) return 1;

  std::signal(SIGINT, stop);
  std::signal(SIGTERM, stop);
  qmini_hardware::SerialPort port(argv[1], baud);
  qmini_hardware::CrsfDecoder decoder;
  auto low = decoder.channels;
  auto high = decoder.channels;
  low.fill(2047);
  const auto start = Clock::now();
  auto report = start + 1s;
  uint64_t previous = 0;
  std::cout << "RX " << argv[1] << " " << baud << " 8N1" << std::endl;
  while (!stopped) {
    const auto before = decoder.rc_frames;
    port.read_pending(decoder);
    if (decoder.rc_frames != before) {
      for (std::size_t i = 0; i < low.size(); ++i) {
        low[i] = std::min(low[i], decoder.channels[i]);
        high[i] = std::max(high[i], decoder.channels[i]);
      }
    }
    const auto now = Clock::now();
    if (now >= report) {
      std::cout << "bytes=" << decoder.bytes << " rc=" << decoder.rc_frames
                << " link=" << decoder.link_frames << " crc_errors=" << decoder.crc_errors;
      if (decoder.link_frames) {
        std::cout << " last_LQ=" << decoder.link_quality << "% last_RSSI1=" << decoder.rssi_dbm;
      }
      if (decoder.rc_frames != previous) {
        std::cout << " CH1-16:";
        for (auto ch : decoder.channels) std::cout << " " << ch;
      }
      std::cout << std::endl;
      previous = decoder.rc_frames;
      report += 1s;
    }
    if (now - start >= std::chrono::seconds(seconds)) break;
    std::this_thread::sleep_for(2ms);
  }
  if (!decoder.rc_frames) return 2;
  std::cout << "Observed ranges:";
  for (std::size_t i = 0; i < low.size(); ++i) {
    std::cout << " CH" << i + 1 << "=" << low[i] << ".." << high[i];
  }
  std::cout << std::endl;
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

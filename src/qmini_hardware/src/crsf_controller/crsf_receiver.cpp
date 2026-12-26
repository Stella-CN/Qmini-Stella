#include "qmini_hardware/crsf.hpp"
#include "qmini_hardware/serial_port.hpp"

#include <diagnostic_msgs/msg/diagnostic_array.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/joy.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>

using namespace std::chrono_literals;

namespace qmini_hardware {
using Clock = std::chrono::steady_clock;
using Joy = sensor_msgs::msg::Joy;
using Diagnostics = diagnostic_msgs::msg::DiagnosticArray;
using Status = diagnostic_msgs::msg::DiagnosticStatus;

class CrsfReceiver : public rclcpp::Node {
public:
  CrsfReceiver() : Node("crsf_receiver") {
    device_ = declare_parameter<std::string>("port", "/dev/ttyTHS1");
    const auto baud = declare_parameter<int64_t>("baud_rate", 420000);
    if (baud < 1 || baud > 4000000) throw std::invalid_argument("Invalid UART baud_rate");
    timeout_ = std::chrono::milliseconds(declare_parameter<int>("timeout_ms", 250));
    if (timeout_ <= 0ms) throw std::invalid_argument("timeout_ms must be positive");

    port_ = std::make_unique<SerialPort>(device_, static_cast<int>(baud));
    joy_ = create_publisher<Joy>("~/joy", rclcpp::SensorDataQoS().keep_last(1));
    status_ = create_publisher<Diagnostics>("~/status", 1);
    timer_ = create_wall_timer(2ms, [this] { poll(); });
    RCLCPP_INFO_STREAM(get_logger(), "Listening on " << device_ << " at " << baud << " 8N1");
  }

private:
  void poll() {
    const auto rc_before = decoder_.rc_frames;
    const auto link_before = decoder_.link_frames;
    port_->read_pending(decoder_);
    const auto time = Clock::now();
    if (decoder_.link_frames != link_before) last_link_ = time;

    // Only a new, CRC-valid 0x16 frame is an input sample. Never replay a stale command.
    if (decoder_.rc_frames != rc_before) {
      last_rc_ = time;
      Joy msg;
      msg.header.stamp = now();
      msg.axes.resize(decoder_.channels.size());
      std::transform(decoder_.channels.begin(), decoder_.channels.end(),
                     msg.axes.begin(), normalize_channel);
      joy_->publish(msg);
    }

    const bool fresh = decoder_.rc_frames && time - last_rc_ < timeout_;
    if (fresh != receiving_ || time >= next_report_) {
      receiving_ = fresh;
      publish_status(time);
      next_report_ = time + 1s;
    }
  }

  void publish_status(Clock::time_point time) {
    Diagnostics report;
    report.header.stamp = now();
    auto &s = report.status.emplace_back();
    s.name = get_fully_qualified_name();
    s.hardware_id = device_;
    s.level = receiving_ ? Status::OK : Status::STALE;
    s.message = receiving_ ? "Receiving RC frames" : "No recent RC frame";
    const auto add = [&s](const std::string &key, auto value) {
      auto &kv = s.values.emplace_back();
      kv.key = key;
      kv.value = std::to_string(value);
    };
    add("bytes", decoder_.bytes);
    add("rc_frames", decoder_.rc_frames);
    add("link_frames", decoder_.link_frames);
    add("crc_errors", decoder_.crc_errors);
    if (decoder_.link_frames && time - last_link_ < 1s) {
      add("uplink_lq_pct", decoder_.link_quality);
      add("uplink_rssi1_dbm", decoder_.rssi_dbm);
      add("uplink_snr_db", decoder_.snr_db);
      if (receiving_ && decoder_.link_quality == 0) {
        s.level = Status::WARN;
        s.message = "Receiver reports zero uplink quality";
      }
    }
    if (receiving_) {
      for (std::size_t i = 0; i < decoder_.channels.size(); ++i) {
        add("CH" + std::to_string(i + 1), decoder_.channels[i]);
      }
    }
    status_->publish(report);
  }

  std::string device_;
  std::chrono::milliseconds timeout_{};
  Clock::time_point last_rc_{}, last_link_{}, next_report_{};
  bool receiving_ = false;
  CrsfDecoder decoder_;
  std::unique_ptr<SerialPort> port_;
  rclcpp::Publisher<Joy>::SharedPtr joy_;
  rclcpp::Publisher<Diagnostics>::SharedPtr status_;
  rclcpp::TimerBase::SharedPtr timer_;
};
}  // namespace qmini_hardware

int main(int argc, char **argv) {
  rclcpp::init(argc, argv);
  int result = 0;
  try {
    rclcpp::spin(std::make_shared<qmini_hardware::CrsfReceiver>());
  } catch (const std::exception &e) {
    RCLCPP_ERROR(rclcpp::get_logger("crsf_receiver"), "%s", e.what());
    result = 1;
  }
  rclcpp::shutdown();
  return result;
}

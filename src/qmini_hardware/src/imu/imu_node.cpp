#include "qmini_hardware/hi91.hpp"
#include "qmini_hardware/serial_port.hpp"

#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/imu.hpp>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>

using namespace std::chrono_literals;

namespace qmini_hardware {
class ImuNode : public rclcpp::Node {
  using Imu = sensor_msgs::msg::Imu;
  using Clock = std::chrono::steady_clock;

public:
  ImuNode() : Node("imu_node"), decoder_([this](const ImuSample &s) { publish(s); }) {
    const auto port = declare_parameter<std::string>("port", "/dev/imu");
    const auto baud = declare_parameter<int>("baud_rate", 115200);
    frame_id_ = declare_parameter<std::string>("frame_id", "imu_link");
    if (frame_id_.empty()) throw std::invalid_argument("frame_id must not be empty");
    port_ = std::make_unique<SerialPort>(port, baud);
    publisher_ = create_publisher<Imu>("imu", 10);
    timer_ = create_wall_timer(2ms, [this] {
      port_->read_pending(decoder_);
      if (Clock::now() >= warn_at_) {
        RCLCPP_WARN_STREAM(get_logger(), "No valid HI91 samples. Check port, baud rate and HI91 output."
                                         << " CRC errors: " << decoder_.crc_errors);
        warn_at_ = Clock::now() + 5s;
      }
    });
    RCLCPP_INFO_STREAM(get_logger(), "Listening for HI91 on " << port << " at " << baud
                       << " 8N1, publishing " << publisher_->get_topic_name());
  }

private:
  void publish(const ImuSample &s) {
    Imu msg;
    // HI91 system_time is not a ROS timestamp. Preserve the configured sensor axes.
    msg.header.stamp = now();
    msg.header.frame_id = frame_id_;
    msg.linear_acceleration.x = s.acceleration[0];
    msg.linear_acceleration.y = s.acceleration[1];
    msg.linear_acceleration.z = s.acceleration[2];
    msg.angular_velocity.x = s.angular_velocity[0];
    msg.angular_velocity.y = s.angular_velocity[1];
    msg.angular_velocity.z = s.angular_velocity[2];
    msg.orientation.w = s.quaternion[0];
    msg.orientation.x = s.quaternion[1];
    msg.orientation.y = s.quaternion[2];
    msg.orientation.z = s.quaternion[3];
    if (!s.has_orientation) msg.orientation_covariance[0] = -1.0;
    publisher_->publish(msg);
    warn_at_ = Clock::now() + 1s;
  }

  std::string frame_id_;
  std::unique_ptr<SerialPort> port_;
  Hi91Decoder decoder_;
  Clock::time_point warn_at_ = Clock::now() + 1s;
  rclcpp::Publisher<Imu>::SharedPtr publisher_;
  rclcpp::TimerBase::SharedPtr timer_;
};
}  // namespace qmini_hardware

int main(int argc, char **argv) {
  rclcpp::init(argc, argv);
  int result = 0;
  try {
    rclcpp::spin(std::make_shared<qmini_hardware::ImuNode>());
  } catch (const std::exception &e) {
    RCLCPP_ERROR(rclcpp::get_logger("imu_node"), "%s", e.what());
    result = 1;
  }
  rclcpp::shutdown();
  return result;
}

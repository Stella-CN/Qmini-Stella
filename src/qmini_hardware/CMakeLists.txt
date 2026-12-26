cmake_minimum_required(VERSION 3.22)
project(qmini_hardware LANGUAGES CXX)

option(CRSF_STANDALONE "Build only the UART probe and decoder tests, without ROS 2" OFF)
include(CTest)

add_library(qmini_serial STATIC src/serial_port.cpp)
target_include_directories(qmini_serial PUBLIC include)
target_compile_features(qmini_serial PUBLIC cxx_std_17)
target_compile_options(qmini_serial PRIVATE -Wall -Wextra -Wpedantic)

if(CRSF_STANDALONE)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  add_subdirectory(src/crsf_controller)
  return()
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(diagnostic_msgs REQUIRED)

add_subdirectory(src/crsf_controller)
add_subdirectory(src/imu)

install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

ament_package()

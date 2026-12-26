add_library(hi91 STATIC hi91.cpp)
target_include_directories(hi91 PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(hi91 PUBLIC cxx_std_17)
target_compile_options(hi91 PRIVATE -Wall -Wextra -Wpedantic)

add_executable(imu_node imu_node.cpp)
target_link_libraries(imu_node PRIVATE hi91 qmini_serial rclcpp::rclcpp ${sensor_msgs_TARGETS})
install(TARGETS imu_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  add_executable(test_hi91 "${PROJECT_SOURCE_DIR}/test/test_hi91.cpp")
  target_link_libraries(test_hi91 PRIVATE hi91)
  add_test(NAME hi91_decoder COMMAND test_hi91)
endif()

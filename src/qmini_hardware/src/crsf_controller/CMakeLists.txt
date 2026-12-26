add_library(crsf STATIC crsf.cpp)
target_include_directories(crsf PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(crsf PUBLIC cxx_std_17)
target_compile_options(crsf PRIVATE -Wall -Wextra -Wpedantic)

add_executable(crsf_probe crsf_probe.cpp)
target_link_libraries(crsf_probe PRIVATE crsf qmini_serial)

if(BUILD_TESTING)
  add_executable(test_crsf "${PROJECT_SOURCE_DIR}/test/test_crsf.cpp")
  target_link_libraries(test_crsf PRIVATE crsf)
  add_test(NAME crsf_decoder COMMAND test_crsf)
endif()

if(CRSF_STANDALONE)
  return()
endif()

add_executable(crsf_receiver crsf_receiver.cpp)
target_link_libraries(crsf_receiver PRIVATE crsf qmini_serial rclcpp::rclcpp
  ${sensor_msgs_TARGETS} ${diagnostic_msgs_TARGETS})
install(TARGETS crsf_probe crsf_receiver DESTINATION lib/${PROJECT_NAME})

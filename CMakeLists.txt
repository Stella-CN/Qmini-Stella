cmake_minimum_required(VERSION 3.22)
project(qmini LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
  message(FATAL_ERROR "Build Qmini in the linux/arm64 Isaac ROS dev container.")
endif()

set(sdk "${CMAKE_CURRENT_SOURCE_DIR}/deps/RoboTamerSdk4Qmini")
if(NOT EXISTS "${sdk}/CMakeLists.txt")
  message(FATAL_ERROR "Run git submodule update --init deps/RoboTamerSdk4Qmini first.")
endif()

# Reuse upstream's sources and compiler settings but never write into its tracked bin/.
find_package(Eigen3 REQUIRED)
add_subdirectory("${sdk}" sdk EXCLUDE_FROM_ALL)
set_target_properties(run_interface PROPERTIES
  EXCLUDE_FROM_ALL FALSE
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  INSTALL_RPATH "$ORIGIN/../lib")
target_link_libraries(run_interface Eigen3::Eigen)
target_link_directories(run_interface PRIVATE "${sdk}/lib/onnx" "${sdk}/lib/m8010motor")

# Keep the SDK's DDS and ONNX libraries private to this executable.
install(TARGETS run_interface RUNTIME DESTINATION bin)
install(FILES
  "${sdk}/lib/onnx/libonnxruntime.so.1"
  "${sdk}/lib/m8010motor/libUnitreeMotorSDK_Arm64.so"
  "${sdk}/thirdparty/lib/aarch64/libddsc.so.0"
  "${sdk}/thirdparty/lib/aarch64/libddscxx.so.0"
  DESTINATION lib)
install(FILES
  "${sdk}/bin/config.yaml"
  "${sdk}/bin/policy.onnx"
  "${sdk}/bin/imu_interface.py"
  "${sdk}/bin/imu_receiver.py"
  "${sdk}/bin/joystick.py"
  DESTINATION bin)
install(FILES "${sdk}/LICENSE" DESTINATION share/RoboTamerSdk4Qmini)

enable_testing()
find_package(yaml-cpp REQUIRED)
add_executable(sdk_policy_test tests/sdk_policy.cpp)
target_compile_features(sdk_policy_test PRIVATE cxx_std_17)
target_include_directories(sdk_policy_test PRIVATE "${sdk}/include")
target_link_libraries(sdk_policy_test PRIVATE Eigen3::Eigen yaml-cpp "${sdk}/lib/onnx/libonnxruntime.so.1")
add_test(NAME sdk_policy COMMAND sdk_policy_test WORKING_DIRECTORY "${sdk}/bin")

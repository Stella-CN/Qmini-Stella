# qmini_hardware

Qmini 的 ROS 2 硬件包。各节点共用包根的 `package.xml` 和构建入口，每个节点在 `src/` 下用独立目录和 `CMakeLists.txt` 管理源码与构建目标。

| 目录 | 用途 |
| --- | --- |
| [`src/crsf_controller/`](src/crsf_controller/) | CRSF 接收节点、探测工具和解码器 |
| [`src/imu/`](src/imu/) | 超核 HI13R2-USB-000 接收节点和 HI91 解码器 |
| [`src/serial_port.cpp`](src/serial_port.cpp) | 两个节点共用的只读、非阻塞串口驱动 |
| `include/qmini_hardware/` | C++ 头文件 |
| `config/` | 串口、波特率和通道超时参数 |
| `launch/` | 各节点的启动文件 |
| `test/` | CRSF 与 HI91 解码、单位转换和异常帧测试 |

## CRSF 遥控器

`crsf_receiver` 读取接收机的串口输出，发布通道和链路状态，不发送串口数据，不发布运动指令。`crsf_probe` 使用相同的串口和解码实现，可独立于 ROS 2 做限时采样。

### 接线与串口

在 Orin Nano Super 开发套件 P3768 载板上，接收机 TX 接 J12 物理 10 脚（UART1 RX），GND 接 9 脚。只读测试无需接 8 脚。断电接线，先确认输出为非反相 3.3 V UART，供电按接收机规格处理。见 [NVIDIA 载板规格书](https://developer.nvidia.com/downloads/assets/embedded/secure/jetson/orin_nano/docs/jetson_orin_nano_devkit_carrier_board_specification_sp.pdf)。

本次实机的 `/dev/ttyTHS1` 对应 `3100000.serial`。使用前核对设备、读权限与端口占用。不要同时运行两个读取程序。主机需要容许当前用户访问串口，容器还需映射设备并加入对应的数字组。

默认值见 [crsf.yaml](config/crsf.yaml)。[ExpressLRS](https://www.expresslrs.org/quick-start/webui/) 默认 420000 波特，[TBS 双线 CRSF 规范](https://github.com/tbs-fpv/tbs-crsf-spec/blob/main/crsf.md) 给出 416666，均为 8N1。按接收机实际输出配置选择。

## 编译与测试

在 Mac 或 Jetson 容器的 `/workspaces/qmini` 执行。使用 [`make full`](../../README.md#容器内常用命令) 编译整个工作区。仅编译硬件包时使用以下命令。

```bash
source /opt/ros/lyrical/setup.bash
colcon --log-base build/ros/log build --base-paths src --packages-select qmini_hardware \
  --build-base build/ros/build --install-base build/ros/install \
  --symlink-install --cmake-args -DCMAKE_BUILD_TYPE=Release
source build/ros/install/local_setup.bash
ros2 pkg executables qmini_hardware
ctest --test-dir build/ros/build/qmini_hardware --output-on-failure --no-tests=error
```

## 单独启动 IMU 节点

[超核 HI13R2-USB-000](https://www.hipnuc.com/hi13.html) 通过 CP2102N 接入 USB。Jetson 宿主机上用 `ls -l /dev/serial/by-id/` 找到该设备，优先使用完整的 by-id 路径。以下示例中的 `/dev/ttyUSB4` 为本机实测端口，插拔后编号可能改变。

```bash
# Jetson 宿主机，按实际设备选择一条
QMINI_IMU=/dev/ttyUSB4 ./scripts/run.sh
QMINI_UART=/dev/ttyTHS1 QMINI_IMU=/dev/ttyUSB4 ./scripts/run.sh
```

脚本将 IMU 映射为容器内的 `/dev/imu`。已有容器的设备映射不同，按[容器说明](../../README.md#在-jetson-进入容器)重建。进入容器并完成编译后执行以下命令。

```bash
source /opt/ros/lyrical/setup.bash
source build/ros/install/local_setup.bash
ros2 launch qmini_hardware imu.launch.xml
```

默认参数见 [imu.yaml](config/imu.yaml)。可在启动命令后添加 `params_file:=/绝对路径/imu.yaml`，或直接运行 `ros2 run qmini_hardware imu_node --ros-args -p port:=/dev/imu -p baud_rate:=115200 -p frame_id:=imu_link`。在另一个已加载工作区的终端检查数据。

```bash
ros2 topic echo /imu --once
ros2 topic hz /imu
```

- `imu_node` 只读接收[默认 HI91 帧](https://download.hipnuc.com/products/imu/cum/start.html)，115200 8N1，标称 100 Hz。上电先静置至少 3 秒。节点不会向设备发送配置指令。若已改用 HI83，需要先恢复 HI91 输出。
- `/imu` 使用 `sensor_msgs/msg/Imu`，每个有效样本发布一次，以 ROS 接收时间为时间戳。加速度单位为 m/s²，保留重力分量，角速度为 rad/s。姿态使用归一化四元数。未知协方差为零，姿态未收敛或四元数无效时 `orientation_covariance[0]` 为 −1。
- 保持[模块输出的坐标轴](https://download.hipnuc.com/products/imu/cum/orient.html)。默认 `COORD 0` 为右、前、上，`COORD 4` 为前、左、上。按实际安装和模块设置定义 `base_link` 到 `imu_link` 的 TF。六轴型号的航向以上电方向为参考，会漂移。
- 仅接受长度、类型和 CRC 正确的 HI91 帧。丢弃上电空帧、加速度或角速度非有限值、量程饱和的样本。连续 1 秒没有有效样本时告警，不重发旧数据。检查串口、波特率和设备输出格式。

协议依据为[超核串口文档](https://download.hipnuc.com/products/imu/cum/serial.html)与[官方 SDK](https://github.com/hipnuc/products/tree/882be0384448041d5ffac6aa576f9a01b2e1a752)。`deps/hipnuc` 供对照验证。RoboTamer SDK 使用另一种分帧协议和特定安装方向，不能直接用于此型号。

## 单独启动 CRSF 节点

在具有 UART 权限的 Jetson 容器中运行。首次创建容器时可用 `QMINI_UART=/dev/ttyTHS1 ./scripts/run.sh` 映射串口。每个新终端都需在工程根目录加载 ROS 2 和本机编译的工作区。

```bash
source /opt/ros/lyrical/setup.bash
source build/ros/install/local_setup.bash
ros2 launch qmini_hardware crsf_controller.launch.xml
```

默认加载包内的 `config/crsf.yaml`。使用其他配置时，在命令末尾加入 `params_file:=/绝对路径/crsf.yaml`，保留配置文件中的节点名 `crsf_receiver`。也可以直接运行节点并指定参数。

```bash
ros2 run qmini_hardware crsf_receiver --ros-args \
  -p port:=/dev/ttyTHS1 -p baud_rate:=420000 -p timeout_ms:=250
```

以上两种启动方式任选一种。新开一个已加载相同环境的终端查看数据。

```bash
ros2 topic echo /crsf_receiver/status --once
ros2 topic hz /crsf_receiver/joy
```

| 话题 | 类型 | 内容 |
| --- | --- | --- |
| `/crsf_receiver/joy` | `sensor_msgs/msg/Joy` | CH1–CH16 依次对应 axes[0]–axes[15]。按 172、992、1811 映射到 −1、0、1，超出范围截断。保留开关通道，buttons 为空 |
| `/crsf_receiver/status` | `diagnostic_msgs/msg/DiagnosticArray` | 约每秒和收帧状态切换时发布。包含字节数、有效通道帧数、链路帧数、CRC 错误计数、最近的链路指标和有效时的原始通道快照 |

节点使用 Linux termios2，每 2 ms 读取一次。仅接受同步字 0xC8 或 0x00、长度合法且 CRC-8/DVB-S2 正确的 0x16 通道帧和 0x14 链路帧。同一次读取有多个通道帧时只发布最新一帧，计数包含全部有效帧。默认连续 250 ms 无新通道帧就报告 STALE，不重发旧值。链路统计不会刷新通道时效，近期上行质量为零时报告 WARN。

收帧正常不能排除接收机在失联时保持通道值。不要直接用原始摇杆控制机器人。需先逐通道核对 Pocket 的模型配置、混控、开关和失联行为。未用通道可能为零，部分 [ELRS 接收机配置](https://github.com/ExpressLRS/ExpressLRS/blob/master/src/src/rx-serial/SerialCRSF.cpp) 会将 CH15/16 用于链路指标。

## 不依赖 ROS 2 的串口探测

在安装了 CMake 和 C++17 编译器的 Linux 主机上，从仓库根目录执行。最后一个参数为采样秒数。

```bash
cmake -S src/qmini_hardware -B build/crsf -DCRSF_STANDALONE=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/crsf -j2
ctest --test-dir build/crsf --output-on-failure
build/crsf/crsf_probe /dev/ttyTHS1 420000 10
```

退出码 0 表示收到有效通道帧，2 表示采样期间没有有效通道帧，1 表示参数或串口错误。若 bytes 增加但 rc 为零，检查波特率、串口协议和对频状态。若 bytes 为零，先检查供电、共地和 RX 引脚。

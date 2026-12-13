# Qmini-Stella

V1.0 在 Apple Silicon Mac 的 Linux ARM64 容器中编译 `RoboTamerSdk4Qmini`。开发镜像 `qmini:5.1.0` 基于 NVIDIA Isaac ROS 5.1 JetPack、Ubuntu 24.04 和 ROS 2 Lyrical。策略测试使用 CPU，无需 GPU 或机器人外设。

## 开发

在 Qmini 仓库根目录初始化 SDK。当前构建只需要这个子模块。

```sh
git submodule update --init deps/RoboTamerSdk4Qmini
```

启动 OrbStack，用 VS Code 打开包含本文件的目录，执行 **Dev Containers: Reopen in Container**。首次打开时会构建本地镜像、编译 SDK 并运行离线测试。容器使用普通用户 `ubuntu`，不映射电机、相机或 GPU。

修改代码后，在容器终端运行同一个构建脚本即可重新编译并测试。

```sh
bash docker/build-sdk.sh
```

- 源码挂载在 `/workspaces/qmini`。容器内的 `build/` 使用独立 Docker 卷，包含 Ninja 缓存、ccache 和 `compile_commands.json`。
- 开发产物在 `build/install/`，镜像内的发布副本在 `/opt/qmini/install/`。修改源码后，使用下方镜像构建命令更新发布副本。
- CMake 复用上游的 `run_interface` 目标。上游 `bin/` 中的预编译程序和日志不进入镜像，编译结果也不会写回子模块。

## 构建和离线检查

在 Mac 的仓库根目录执行，可独立于 VS Code 使用。

```sh
docker build --platform linux/arm64 -t qmini:5.1.0 -f docker/Dockerfile .
docker run --rm --network none --read-only qmini:5.1.0 \
  /lib/ld-linux-aarch64.so.1 --list /opt/qmini/install/bin/run_interface
```

构建时可用 `--build-arg UBUNTU_MIRROR=https://ports.ubuntu.com/ubuntu-ports` 覆盖默认的中科大镜像源。

`sdk_policy` 测试从 `config.yaml` 读取观测维度、历史长度和动作维度，使用 SDK 自带的 ONNX Runtime 对 `policy.onnx` 做一次零输入推理，检查输出形状和数值。上面的动态加载器命令只解析依赖，不调用控制器入口。

## 导出到 Jetson

在 Mac 导出同一份镜像，将两个文件一起传到目标设备。

```sh
mkdir -p dist
docker image save --platform linux/arm64 -o dist/qmini-5.1.0-linux-arm64.tar qmini:5.1.0
(cd dist && shasum -a 256 qmini-5.1.0-linux-arm64.tar > qmini-5.1.0-linux-arm64.tar.sha256)
```

在 Jetson 的文件所在目录校验并加载，再重复上面的动态库检查。加载镜像需要 Docker 访问权限。

```sh
sha256sum -c qmini-5.1.0-linux-arm64.tar.sha256 && docker image load -i qmini-5.1.0-linux-arm64.tar
```

**实机边界**　当前版本只验证编译、链接和离线推理。上游控制器初始化时会打开串口并创建电机线程，且需要可写的日志目录。完成串口、网卡、IMU 和关节映射适配前，请勿直接启动 `run_interface`。RealSense、cuVSLAM 和 Nav2 留待后续阶段。

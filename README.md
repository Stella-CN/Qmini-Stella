# Qmini-Stella

macOS 和 Jetson 共用 `qmini-dev:5.1.0`（Linux ARM64、Isaac ROS 5.1 JetPack、Ubuntu 24.04、ROS 2 Lyrical）。镜像只提供环境。两端各自把工程挂载到 `/workspaces/qmini`，以普通用户 `stella`（UID/GID `1000:1000`，主目录 `/home/stella`）工作。

正式 ROS 2 包位于 `src/`。 [qmini_hardware](src/qmini_hardware/README.md) 包含 CRSF 遥控器和超核 HI13R2 IMU 节点。`deps/` 下的子模块仅供参考，构建镜像、启动容器和编译工程都无需初始化子模块。需要查看[超核官方 SDK](https://github.com/hipnuc/products) 时执行 `git submodule update --init --depth 1 deps/hipnuc`。

## 在 Mac 构建环境镜像

启动 OrbStack，在 Qmini 仓库根目录执行。基础镜像需已在本地，具体标签和摘要见 [Dockerfile](docker/Dockerfile)。

```sh
docker build --platform linux/arm64 --pull=false --network=none --provenance=false \
  -t qmini-dev:5.1.0 -f docker/Dockerfile .
```

仅环境依赖变化时需要重新构建。修改工程源码后直接在容器内编译。镜像不包含源码、模型或工程编译产物。

## 在 Mac 开发

用 VS Code 打开 Qmini 仓库，执行 **Dev Containers: Reopen in Container**。若旧容器仍为 `build/` 挂载独立卷，请先保存工作，执行 **Dev Containers: Rebuild Container**，再运行 `make full`。旧卷中的产物不会自动迁移。

[Dev Container](.devcontainer/devcontainer.json) 直接使用本地镜像，将整个工程绑定到 `/workspaces/qmini`。打开工程时不自动编译或启动节点。

## 将同一份镜像交给 Jetson

在 Mac 的仓库根目录导出并传输镜像。以下命令使用 SSH 别名 `JetsonOrinNano`。工程文件需单独同步到 Jetson，镜像归档不携带工程。

```sh
mkdir -p dist
docker image save --platform linux/arm64 -o dist/qmini-dev-5.1.0-linux-arm64.tar qmini-dev:5.1.0
(cd dist && shasum -a 256 qmini-dev-5.1.0-linux-arm64.tar > qmini-dev-5.1.0-linux-arm64.tar.sha256)
ssh JetsonOrinNano 'mkdir -p /home/stella/Projects/Qmini/dist'
scp dist/qmini-dev-5.1.0-linux-arm64.tar* JetsonOrinNano:/home/stella/Projects/Qmini/dist/
```

在 Jetson 上以有 Docker 访问权限的用户执行，校验通过后加载镜像。

```sh
cd /home/stella/Projects/Qmini
(cd dist && sha256sum -c qmini-dev-5.1.0-linux-arm64.tar.sha256) && \
  docker image load -i dist/qmini-dev-5.1.0-linux-arm64.tar
```

## 在 Jetson 进入容器

[run.sh](scripts/run.sh) 自动读取工程根目录的 `.env`。首次配置可复制 [示例文件](.env.example)，按本机设备填写串口路径。已有 `.env` 时直接编辑即可。该文件由 Git 忽略，每台机器单独配置。

```sh
cd /home/stella/Projects/Qmini
ls -l /dev/serial/by-id/
cp -n .env.example .env
```

例如，手柄使用 `/dev/ttyTHS1`，IMU 使用 `/dev/ttyUSB4` 时，`.env` 内容如下。

```dotenv
QMINI_UART=/dev/ttyTHS1
QMINI_IMU=/dev/ttyUSB4
```

`QMINI_UART` 按原路径映射手柄串口，`QMINI_IMU` 将 IMU 串口只读映射到容器的 `/dev/imu`。命令行环境变量优先于文件，包括显式传入的空值。创建容器时，未配置或留空的设备不映射。复用容器时，配置须与现有映射一致。

```sh
./scripts/run.sh
```

首次执行创建 `qmini-dev` 容器，使用 NVIDIA Runtime 和主机网络。再次执行时启动已停止的容器或进入运行中的容器。默认打开 Bash，不启动节点，退出 Shell 后容器继续运行。也可执行单条命令，如 `./scripts/run.sh pwd`。

其他 Bash 脚本可在工程根目录执行 `source scripts/load_env.sh` 读取配置。每行写一个 `QMINI_名称=值`，名称使用大写字母、数字和下划线。值按原文读取，无需引号，注释单独占一行。

镜像、工程路径或串口配置改变后，脚本会拒绝复用旧容器。先保存容器内未写入挂载目录的数据，确认没有运行中的任务，再执行 `docker stop qmini-dev` 和 `docker rm qmini-dev`，重新调用脚本。工程和构建产物都保留在 Jetson 宿主机上。

## 核对镜像和挂载

Mac 和 Jetson 的容器均命名为 `qmini-dev`。在两端宿主机分别执行以下命令。

```sh
docker image inspect --platform linux/arm64 --format '{{.Id}}' qmini-dev:5.1.0
docker container inspect --format '{{.ImageManifestDescriptor.Digest}}' qmini-dev
docker container inspect --format '{{range .Mounts}}{{println .Type .Source .Destination .RW}}{{end}}' qmini-dev
```

两端运行容器的 ARM64 镜像摘要应与导入的镜像一致。工程应以可写方式绑定到 `/workspaces/qmini`，其下的 `build/` 不应有单独的挂载项。镜像一致不会同步两端的工程文件。

## 容器内常用命令

在 Mac 或 Jetson 的开发容器内，进入 `/workspaces/qmini` 执行。根目录 [Makefile](Makefile) 只调用对应脚本。

| 命令 | 脚本 | 行为 |
| --- | --- | --- |
| `make full` | [full.sh](scripts/full.sh) | 加载 ROS 2 Lyrical，刷新 CMake 缓存，以 Release 模式构建 `src/` 下的功能包，使用符号链接安装 |
| `make clean` | [clean.sh](scripts/clean.sh) | 删除工程根目录下的 `build/`、`install/` 和 `log/` 及其全部内容 |
| `make launch` | [launch.sh](scripts/launch.sh) | 预留入口，当前不启动任何节点 |

`make full` 在 Qmini 根目录下生成三个平级目录，分别存放编译产物（`build/`）、安装结果（`install/`）和构建日志（`log/`）。三者在对应宿主机上直接可见，均由 Git 忽略。

colcon 只扫描 `src/`。需要编译 `deps/` 中的源码时，由使用它的功能包在 `CMakeLists.txt` 里用 `add_subdirectory` 指定源码目录和构建目录，并链接所需目标。

编译后，在需要运行 ROS 2 命令的终端加载工作区。

```bash
source install/setup.bash
```

新终端需要重新加载 ROS 2 和工作区。硬件节点的测试和运行命令见 [qmini_hardware 使用说明](src/qmini_hardware/README.md)。

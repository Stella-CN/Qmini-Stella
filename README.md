# Qmini-Stella

macOS 和 Jetson 共用 `qmini-dev:5.1.0`（Linux ARM64、Isaac ROS 5.1 JetPack、Ubuntu 24.04、ROS 2 Lyrical）。镜像只提供环境。两端各自把工程挂载到 `/workspaces/qmini`，以普通用户 `stella`（UID/GID `1000:1000`，主目录 `/home/stella`）工作。

正式 ROS 2 包位于 `src/`，见 [qmini_hardware](src/qmini_hardware/README.md)。`deps/` 下的 Qmini_lab、RoboTamer4Qmini 和 RoboTamerSdk4Qmini 仅供参考。构建镜像、启动容器和编译工程都无需初始化子模块。

## 在 Mac 构建环境镜像

启动 OrbStack，在 Qmini 仓库根目录执行。基础镜像需已在本地，具体标签和摘要见 [Dockerfile](docker/Dockerfile)。

```sh
docker build --platform linux/arm64 --pull=false --network=none --provenance=false \
  -t qmini-dev:5.1.0 -f docker/Dockerfile .
```

仅环境依赖变化时需要重新构建。修改工程源码后直接在容器内编译。镜像不包含源码、模型或工程编译产物。

## 在 Mac 开发

用 VS Code 打开 Qmini 仓库，执行 **Dev Containers: Reopen in Container**。若当前窗口仍连接旧容器，先保存工作，再使用 **Dev Containers: Rebuild Container** 切换到新镜像。

[Dev Container](.devcontainer/devcontainer.json) 直接使用本地镜像。工程根目录绑定到容器，`build/` 使用独立的 Docker 卷。打开工程时不自动编译或启动节点。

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

```sh
cd /home/stella/Projects/Qmini
./scripts/run.sh
```

[run.sh](scripts/run.sh) 根据脚本位置定位工程。首次创建 `qmini-dev` 容器，使用 NVIDIA Runtime 和主机网络。再次执行时启动已停止的容器或进入运行中的容器。默认打开 Bash，退出 Shell 后容器继续运行。也可执行单条命令，如 `./scripts/run.sh pwd`。

默认不映射串口，不运行机器人程序。需要串口时，创建和再次进入容器都使用 `QMINI_UART=/dev/ttyTHS1 ./scripts/run.sh`，按实际端口修改。脚本会映射该设备并添加设备所属的数字组。

镜像、工程路径或串口配置改变后，脚本会拒绝复用旧容器。先保存容器内未写入挂载目录的数据，确认没有运行中的任务，再执行 `docker stop qmini-dev` 和 `docker rm qmini-dev`，重新调用脚本。Jetson 的 `build/` 保留在宿主机工程内。

## 核对镜像和挂载

Mac 和 Jetson 的容器均命名为 `qmini-dev`。在两端宿主机分别执行以下命令。

```sh
docker image inspect --platform linux/arm64 --format '{{.Id}}' qmini-dev:5.1.0
docker container inspect --format '{{.ImageManifestDescriptor.Digest}}' qmini-dev
docker container inspect --format '{{range .Mounts}}{{println .Type .Source .Destination .RW}}{{end}}' qmini-dev
```

两端运行容器的 ARM64 镜像摘要应与导入的镜像一致。工程挂载目标应为 `/workspaces/qmini` 且可写。镜像一致不会同步两端的工程文件。

## 按需编译工程

在 `src/` 添加 ROS 2 包后，在任一容器的工程根目录执行以下命令。只扫描 `src/`，将编译、安装和日志文件放到 `build/` 下。

```bash
source /opt/ros/lyrical/setup.bash
colcon --log-base build/ros/log build --base-paths src \
  --build-base build/ros/build --install-base build/ros/install
source build/ros/install/local_setup.bash
```

新终端需要重新加载 ROS 2 和工作区。硬件节点的测试和运行命令见 [qmini_hardware 使用说明](src/qmini_hardware/README.md)。

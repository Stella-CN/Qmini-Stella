FROM nvcr.io/nvidia/isaac/ros:isaac_ros_d809a261531360c41d997bff5861281a-arm64-jetpack@sha256:16500cbfd1972bfb3ba95a7263f495a2164458638fa3a8120e07d6123102bfe9 AS dev

SHELL ["/bin/bash", "-eo", "pipefail", "-c"]
ARG UBUNTU_MIRROR=https://mirrors.ustc.edu.cn/ubuntu-ports

# V1.0 only needs Ubuntu packages. Keep the base image's ROS/NVIDIA sources and pins.
RUN --mount=type=cache,target=/var/lib/apt/lists,sharing=locked \
    --mount=type=tmpfs,target=/tmp \
    test "$(dpkg --print-architecture)" = arm64 && test "$ROS_DISTRO" = lyrical && \
    sed "s|http://ports.ubuntu.com/ubuntu-ports/|$UBUNTU_MIRROR/|g" \
        /etc/apt/sources.list.d/ubuntu.sources > /tmp/ubuntu.sources && \
    apt_opts=(-o Dir::Etc::sourcelist=/tmp/ubuntu.sources -o Dir::Etc::sourceparts=- -o Acquire::Retries=3) && \
    apt-get "${apt_opts[@]}" update -o APT::Update::Error-Mode=any && \
    apt-get "${apt_opts[@]}" install -y --no-install-recommends \
        ccache ninja-build libeigen3-dev libjsoncpp-dev libyaml-cpp-dev \
        python3-dev python3-serial python3-venv

# The SDK embeds the system Python interpreter. Make the pinned ARM64 wheel visible to it.
ENV PYGAME_HIDE_SUPPORT_PROMPT=1
RUN --mount=type=tmpfs,target=/tmp \
    python3 -m venv /tmp/pip-env && \
    echo 'pygame==2.6.1 --hash=sha256:c47a6938de93fa610accd4969e638c2aebcb29b2fca518a84c3a39d91ab47116' > /tmp/pygame.txt && \
    /tmp/pip-env/bin/pip install --disable-pip-version-check --no-cache-dir --only-binary=:all: \
        --require-hashes --target /usr/local/lib/python3.12/dist-packages -r /tmp/pygame.txt && \
    python3 -c "import pygame, serial"

ENV USERNAME=ubuntu CMAKE_BUILD_PARALLEL_LEVEL=2
RUN install -d -o ubuntu -g ubuntu /workspaces/qmini/build
USER ubuntu
WORKDIR /workspaces/qmini

FROM dev AS sdk-build
COPY CMakeLists.txt ./
COPY docker/build-sdk.sh docker/
COPY tests/sdk_policy.cpp tests/
COPY deps/RoboTamerSdk4Qmini/ deps/RoboTamerSdk4Qmini/
RUN bash docker/build-sdk.sh

FROM dev AS qmini
COPY --from=sdk-build /workspaces/qmini/build/install/ /opt/qmini/install/
# Resolve all runtime dependencies in the final image without starting motor threads.
RUN /lib/ld-linux-aarch64.so.1 --list /opt/qmini/install/bin/run_interface
CMD ["/bin/bash"]

#!/usr/bin/env bash
set -eo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
source /opt/ros/lyrical/setup.bash

exec colcon --log-base build/ros/log build \
    --base-paths src \
    --build-base build/ros/build \
    --install-base build/ros/install \
    --symlink-install \
    --cmake-clean-cache \
    --cmake-args -DCMAKE_BUILD_TYPE=Release

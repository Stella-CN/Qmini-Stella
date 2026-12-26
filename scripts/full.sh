#!/usr/bin/env bash
set -eo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
source /opt/ros/lyrical/setup.bash

exec colcon build \
    --base-paths src \
    --symlink-install \
    --cmake-clean-cache \
    --cmake-args -DCMAKE_BUILD_TYPE=Release

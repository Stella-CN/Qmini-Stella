#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
# Keep the build volume and non-colcon outputs such as build/crsf.
rm -rf -- build/ros/build build/ros/install build/ros/log

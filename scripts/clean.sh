#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
if mountpoint -q build; then
    echo "build/ 仍是独立挂载点，请先重建开发容器。" >&2
    exit 1
fi

rm -rf -- build install log

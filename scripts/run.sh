#!/usr/bin/env bash
set -euo pipefail

image=qmini-dev:5.1.0
name=qmini-dev
project=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
workspace=/workspaces/qmini
uart=${QMINI_UART:-}

docker info --format '{{.ServerVersion}}' >/dev/null
if ! image_id=$(docker image inspect --format '{{.Id}}' "$image" 2>/dev/null); then
    echo "本机缺少 $image，请先用 docker image load 导入 Mac 导出的镜像。" >&2
    exit 1
fi

if docker container inspect "$name" >/dev/null 2>&1; then
    current=$(docker inspect -f '{{.Image}}' "$name")
    mount=$(docker inspect -f '{{range .Mounts}}{{if eq .Destination "/workspaces/qmini"}}{{.Source}}{{end}}{{end}}' "$name")
    device=$(docker inspect -f '{{range .HostConfig.Devices}}{{.PathOnHost}}{{end}}' "$name")
    if [[ $current != "$image_id" || $mount != "$project" || $device != "$uart" ]]; then
        echo "$name 的镜像、工程路径或串口配置不一致。请检查并按 README 重建容器。" >&2
        exit 1
    fi
    if [[ $(docker inspect -f '{{.State.Running}}' "$name") != true ]]; then
        docker start "$name" >/dev/null
    fi
else
    devices=()
    if [[ -n $uart ]]; then
        if [[ ! -c $uart ]]; then
            echo "找不到串口设备 $uart" >&2
            exit 1
        fi
        devices=(--device "$uart" --group-add "$(stat -c %g "$uart")")
    fi
    docker run --detach --init --pull=never --name "$name" \
        --runtime=nvidia --network=host \
        --mount "type=bind,source=$project,target=$workspace" --workdir "$workspace" \
        "${devices[@]}" "$image" sleep infinity >/dev/null
fi

terminal=(-i)
if [[ -t 0 && -t 1 ]]; then
    terminal+=(-t)
fi
if (( $# == 0 )); then
    set -- /bin/bash
fi
exec docker exec "${terminal[@]}" "$name" "$@"

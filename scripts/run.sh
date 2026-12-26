#!/usr/bin/env bash
set -euo pipefail

image=qmini-dev:5.1.0
name=qmini-dev
project=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
workspace=/workspaces/qmini
source "$project/scripts/load_env.sh"
uart=${QMINI_UART:-}
imu=${QMINI_IMU:-}

docker info --format '{{.ServerVersion}}' >/dev/null
if ! image_id=$(docker image inspect --format '{{.Id}}' "$image" 2>/dev/null); then
    echo "本机缺少 $image，请先用 docker image load 导入 Mac 导出的镜像。" >&2
    exit 1
fi

if docker container inspect "$name" >/dev/null 2>&1; then
    current=$(docker inspect -f '{{.Image}}' "$name")
    mount=$(docker inspect -f '{{range .Mounts}}{{if eq .Destination "/workspaces/qmini"}}{{.Source}}{{end}}{{end}}' "$name")
    devices=$(docker inspect -f '{{range .HostConfig.Devices}}{{.PathOnHost}}:{{.PathInContainer}}:{{.CgroupPermissions}}|{{end}}' "$name")
    requested="${uart:+$uart:$uart:rwm|}${imu:+$imu:/dev/imu:r|}"
    if [[ $current != "$image_id" || $mount != "$project" || $devices != "$requested" ]]; then
        echo "$name 的镜像、工程路径或串口配置不一致。请检查并按 README 重建容器。" >&2
        exit 1
    fi
    if [[ $(docker inspect -f '{{.State.Running}}' "$name") != true ]]; then
        docker start "$name" >/dev/null
    fi
else
    for port in "$uart" "$imu"; do
        if [[ -n $port && ! -c $port ]]; then
            echo "找不到串口设备 $port" >&2
            exit 1
        fi
    done
    run_args=(--runtime=nvidia --network=host)
    uart_gid=
    if [[ -n $uart ]]; then
        uart_gid=$(stat -Lc %g "$uart")
        run_args+=(--device "$uart" --group-add "$uart_gid")
    fi
    if [[ -n $imu ]]; then
        run_args+=(--device "$imu:/dev/imu:r")
        imu_gid=$(stat -Lc %g "$imu")
        if [[ $imu_gid != "$uart_gid" ]]; then
            run_args+=(--group-add "$imu_gid")
        fi
    fi
    docker run --detach --init --pull=never --name "$name" \
        "${run_args[@]}" \
        --mount "type=bind,source=$project,target=$workspace" --workdir "$workspace" \
        "$image" sleep infinity >/dev/null
fi

terminal=(-i)
if [[ -t 0 && -t 1 ]]; then
    terminal+=(-t)
fi
if (( $# == 0 )); then
    set -- /bin/bash
fi
exec docker exec "${terminal[@]}" "$name" "$@"

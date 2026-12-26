# Isaac ROS 5.1, JetPack (linux/arm64).
FROM nvcr.io/nvidia/isaac/ros:isaac_ros_d809a261531360c41d997bff5861281a-arm64-jetpack@sha256:16500cbfd1972bfb3ba95a7263f495a2164458638fa3a8120e07d6123102bfe9

# Keep the base account's UID/GID (1000:1000) for bind mounts and build volumes.
RUN groupmod -n stella ubuntu && \
    usermod -l stella -d /home/stella -m -c stella ubuntu && \
    install -d -o stella -g stella /workspaces/qmini/build
ENV USERNAME=stella
USER stella
WORKDIR /workspaces/qmini

# 01｜现有 Linux 快速路径与 macOS 容器备选

## 0. 目标 Mac 已有 Linux：先走这条快速路径

在现有 Linux Terminal 中执行：

```bash
uname -s
uname -m
cat /etc/os-release
printf 'DISPLAY=%s\n' "${DISPLAY:-}"
```

满足下面四条即可跳过本章后面的 Docker/noVNC 内容，直接使用现有 Linux：

- `uname -s` 输出 `Linux`；
- 系统为 Ubuntu 22.04；
- `uname -m` 为 `aarch64`（Apple Silicon）或 `x86_64`（Intel）；
- 有图形桌面，`DISPLAY` 非空，能打开普通 GUI 程序。

建立后续文档固定使用的目录：

```bash
sudo mkdir -p /workspace /logs /opt/unitree_robotics
sudo chown -R "$USER":"$(id -gn)" /workspace /logs
```

安装依赖：

```bash
sudo apt-get update
sudo apt-get install -y \
  ca-certificates curl git file procps iproute2 \
  build-essential cmake ninja-build pkg-config \
  libyaml-cpp-dev libspdlog-dev libboost-all-dev \
  libglfw3-dev libeigen3-dev libfmt-dev zlib1g-dev \
  libgl1-mesa-dev libgl1-mesa-dri libglx-mesa0 mesa-utils
```

验证 OpenGL：

```bash
glxinfo -B
```

然后直接进入 [02｜官方仓库下载、依赖与编译顺序](02_build_from_source.md)。在现有 Linux 中：

- 所有 `docker exec ...` 包装都省略，直接运行代码块里的 Linux 命令；
- SDK 安装步骤把 `docker exec -u root ... cmake --install ...` 换成：

  ```bash
  sudo cmake --install /workspace/unitree_sdk2/build
  ```

- MuJoCo 直接在当前 Linux 桌面显示，不启动 Xvfb/noVNC；
- 运行时仍必须使用 DDS `lo`、domain `1`，不能因为是 Linux 就改成物理网卡。

如果现有系统不是 Ubuntu 22.04，不要为了赶时间原生修 glibc/ABI；使用本章后面的 Ubuntu 22.04 容器备选。

## 1. Docker 备选架构

目标不是在 macOS 进程中直接运行 Unitree 控制链，而是在 Mac 上建立一个与 CPU 同架构的 Ubuntu 22.04 容器：

```text
Mac 浏览器
  └─ http://127.0.0.1:6080（只绑定本机）
       └─ noVNC/websockify
            └─ Xvfb :99 + Openbox + Mesa llvmpipe
                 └─ unitree_mujoco 窗口

同一个 Ubuntu 22.04 容器
  ├─ unitree_mujoco  ─┐
  └─ g1_ctrl          ├─ DDS interface=lo, domain=1
                      └─ 不接触 Mac 的 en0/真实机器人网络
```

Apple Silicon 使用 Linux arm64，Intel Mac 使用 Linux amd64。不要在 M 系列 Mac 上强制 `linux/amd64`，也不要安装 NVIDIA/CUDA；Docker Desktop for Mac 不能把 5060 或 Metal 当成普通 Linux CUDA GPU透传，本项目只需 Mesa CPU 渲染即可。

## 2. Mac 主机预检

在 Mac Terminal 中执行：

```bash
sw_vers
uname -m
sysctl -n kern.hv_support
```

预期：

- `uname -m` 为 `arm64`：Apple Silicon 路线。
- `uname -m` 为 `x86_64`：Intel 路线。
- `kern.hv_support` 必须是 `1`。

安装与启动 Docker Desktop，使用官方说明：

<https://docs.docker.com/desktop/setup/install/mac-install/>

安装后验证：

```bash
docker version
docker compose version
docker info --format '{{.OSType}} {{.Architecture}}'
```

必须看到 Linux daemon；只看到 Client 而 Server 报错，说明 Docker Desktop 尚未启动完成。

资源建议不是硬门槛，但用于黑客松演示应给 Docker Desktop：

- 4 个或更多 CPU core；
- 8 GB 或更多内存；
- 20 GB 或更多可用磁盘；
- 1 GB shared memory 给 GUI 容器。

Docker 官方最低内存是 4 GB，但同时编译四个仓库和软件 OpenGL 时，8 GB 更稳。

## 3. 创建持久工作目录

以下命令都在 Mac Terminal 运行。路径不依赖具体用户名：

```bash
export G1_WS="$HOME/unitree_g1_ws"
export G1_LOGS="$HOME/unitree_g1_logs"
mkdir -p "$G1_WS" "$G1_LOGS"
```

官方仓库和编译产物放在 `G1_WS`，运行日志放在 `G1_LOGS`。不要把它们放入本交接仓库，以免误提交大文件、上游源码或构建产物。

确定容器平台：

```bash
case "$(uname -m)" in
  arm64)  export G1_PLATFORM=linux/arm64 ;;
  x86_64) export G1_PLATFORM=linux/amd64 ;;
  *) echo "Unsupported Mac architecture: $(uname -m)"; exit 1 ;;
esac
printf 'Using %s\n' "$G1_PLATFORM"
```

拉取并创建一个长期存在的基础容器：

```bash
docker pull --platform "$G1_PLATFORM" ubuntu:22.04

docker run -d \
  --name g1-mujoco-dev \
  --platform "$G1_PLATFORM" \
  --shm-size=1g \
  -p 127.0.0.1:6080:6080 \
  -v "$G1_WS:/workspace" \
  -v "$G1_LOGS:/logs" \
  ubuntu:22.04 \
  sleep infinity
```

安全要求：

- 端口映射必须是 `127.0.0.1:6080:6080`，不能省略前面的 `127.0.0.1`。
- 不使用 `--network host`。
- 不使用 `--privileged`。
- 不挂载 `/dev`、Mac 网络设备或 Docker socket。
- 默认 bridge 网络仅用于下载依赖；仿真器与控制器内部仍强制走 `lo`。

验证容器实际架构：

```bash
docker exec g1-mujoco-dev uname -m
```

Apple Silicon 应输出 `aarch64`，Intel 应输出 `x86_64`。不符合就删除这个空容器后按正确 `G1_PLATFORM` 重建，不能继续编译。

## 4. 安装 Ubuntu 构建与显示依赖

进入 root shell：

```bash
docker exec -it -u root g1-mujoco-dev bash
```

在容器内执行：

```bash
export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y \
  ca-certificates curl git file procps iproute2 \
  build-essential cmake ninja-build pkg-config \
  libyaml-cpp-dev libspdlog-dev libboost-all-dev \
  libglfw3-dev libeigen3-dev libfmt-dev zlib1g-dev \
  libgl1-mesa-dev libgl1-mesa-dri libglx-mesa0 mesa-utils \
  xvfb x11vnc novnc websockify openbox dbus-x11 xterm \
  fonts-dejavu-core
```

建立非 root 运行用户：

```bash
useradd --create-home --shell /bin/bash --uid 1000 unitree
chown -R unitree:unitree /workspace /logs
mkdir -p /tmp/runtime-unitree
chown unitree:unitree /tmp/runtime-unitree
chmod 700 /tmp/runtime-unitree
```

退出 root shell：

```bash
exit
```

后续下载源码、编译和运行 GUI 都使用 `-u unitree`。只有把 SDK 安装到 `/opt/unitree_robotics` 的那一步回到 root。

## 5. 手动启动浏览器显示栈

本项目不提供一键脚本。每次容器重启后，按顺序执行下面四条命令。

启动虚拟 X server：

```bash
docker exec -d -u unitree \
  g1-mujoco-dev \
  Xvfb :99 -screen 0 1440x900x24 -ac +extension GLX +render -noreset
```

启动轻量窗口管理器：

```bash
docker exec -d -u unitree \
  -e DISPLAY=:99 \
  -e XDG_RUNTIME_DIR=/tmp/runtime-unitree \
  g1-mujoco-dev \
  openbox-session
```

启动只监听容器 loopback 的 VNC server：

```bash
docker exec -d -u unitree \
  g1-mujoco-dev \
  x11vnc -display :99 -forever -shared -nopw -localhost -rfbport 5900
```

启动 noVNC 网关：

```bash
docker exec -d -u unitree \
  g1-mujoco-dev \
  websockify --web=/usr/share/novnc 6080 localhost:5900
```

确认端口：

```bash
docker exec g1-mujoco-dev bash -lc "ss -ltnp | grep -E ':(5900|6080)'"
```

Mac 浏览器打开：

<http://127.0.0.1:6080/vnc.html?autoconnect=true&resize=scale>

这里不设 VNC 密码的前提是 Docker 端口只绑定 `127.0.0.1`。若端口暴露成 `0.0.0.0:6080`，立即停止容器并重建端口映射。

## 6. 验证软件 OpenGL

```bash
docker exec -it -u unitree \
  -e DISPLAY=:99 \
  -e LIBGL_ALWAYS_SOFTWARE=1 \
  -e XDG_RUNTIME_DIR=/tmp/runtime-unitree \
  g1-mujoco-dev \
  glxinfo -B
```

预期 renderer 通常包含 `llvmpipe`。这说明走 Mesa CPU 渲染，是本方案的预期行为。若 `glxinfo` 报 `unable to open display :99`，先检查 Xvfb 进程：

```bash
docker exec g1-mujoco-dev pgrep -a Xvfb
```

单个 G1 的物理计算和 ONNX CPU 推理不需要 CUDA。显示性能不足时，优先把 Xvfb 分辨率降到 `1280x720x24`，不要切换 x86 模拟或安装不相关 GPU 栈。

## 7. 容器的暂停、恢复和销毁

停止但保留已装环境：

```bash
docker stop g1-mujoco-dev
```

恢复：

```bash
docker start g1-mujoco-dev
```

恢复后要重新执行第 5 节的四个显示进程命令。源码和日志因为 bind mount 在 Mac 上，不会随容器停止丢失。

只有明确要重做 Ubuntu 环境时才删除容器：

```bash
docker rm -f g1-mujoco-dev
```

这条命令不会删除 Mac 上的 `$HOME/unitree_g1_ws` 和 `$HOME/unitree_g1_logs`，但执行前仍应确认容器名精确等于 `g1-mujoco-dev`。

## 8. Docker 不可用时的备选

如果目标机器因组织政策不能安装 Docker Desktop，可以建立**同 CPU 架构**的 Ubuntu 22.04 虚拟机：Apple Silicon 选 ARM64，Intel 选 x86_64。虚拟机有桌面时可跳过 Xvfb/noVNC，其余仓库、提交、依赖、源码修改和命令完全沿用后续文档。

这是备选，不要同时维护容器和虚拟机两套结果；首次实现仍以本章 Docker 路线为准。

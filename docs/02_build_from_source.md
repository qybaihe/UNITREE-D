# 02｜官方仓库下载、依赖与编译顺序

若目标 Mac 上现有的是 Ubuntu 22.04 Linux，请直接在该 Linux Terminal 执行本章命令，工作路径仍使用 `/workspace`，并忽略所有 `docker exec` 包装。若使用 Docker 备选，本章 Linux 命令在 `g1-mujoco-dev` 容器内执行。不要把命令合并成未经检查的一键安装脚本；每完成一节就核对输出。

## 1. 进入开发 shell

现有 Linux 用户直接执行 `cd /workspace`，然后从第 2 节开始。

Docker 备选才执行下面命令：

在 Mac Terminal 执行：

```bash
docker exec -it -u unitree \
  -e DISPLAY=:99 \
  -e LIBGL_ALWAYS_SOFTWARE=1 \
  -e XDG_RUNTIME_DIR=/tmp/runtime-unitree \
  g1-mujoco-dev \
  bash
```

容器内确认：

```bash
whoami
uname -m
pwd
```

应分别看到 `unitree`、`aarch64` 或 `x86_64`。工作根目录固定为 `/workspace`。

## 2. 克隆四个官方仓库并锁定提交

```bash
cd /workspace

git clone https://github.com/unitreerobotics/unitree_sdk2.git
git -C unitree_sdk2 checkout --detach 9754cd153af3da471b0fe5f3aa535e426fb11db3

git clone https://github.com/unitreerobotics/unitree_mujoco.git
git -C unitree_mujoco checkout --detach 4134cb5dc7ff1ba7f484deda48b5274b58694519

git clone https://github.com/unitreerobotics/unitree_rl_lab.git
git -C unitree_rl_lab checkout --detach 4960b84732b0c2ec593dccbfe963fda1bcd7b1e3

git clone https://github.com/unitreerobotics/unitree_rl_mjlab.git
git -C unitree_rl_mjlab checkout --detach 1425b15f73bd4095f0df53709d7c389c3eb9e790
```

如果任一目录已经存在，不要先删除或 `git reset --hard`。先执行：

```bash
git -C /workspace/目录名 status --short --branch
git -C /workspace/目录名 rev-parse HEAD
```

若工作树有未知改动，停止并让用户确认；若干净，才可以 `git fetch` 后 checkout 固定提交。

一次性核对：

```bash
git -C /workspace/unitree_sdk2 rev-parse HEAD
git -C /workspace/unitree_mujoco rev-parse HEAD
git -C /workspace/unitree_rl_lab rev-parse HEAD
git -C /workspace/unitree_rl_mjlab rev-parse HEAD
```

输出必须与 `00_verified_baseline.md` 完全一致。

无需运行 `git lfs pull`。本次需要的 ONNX、`.onnx.data` 和 `.npz` 都是固定提交中的普通 Git 文件。

## 3. 下载对应架构的 MuJoCo 3.3.6

```bash
mkdir -p /workspace/deps
cd /workspace/deps

case "$(uname -m)" in
  aarch64)
    export G1_MUJOCO_FILE=mujoco-3.3.6-linux-aarch64.tar.gz
    export G1_MUJOCO_SHA=dd6389a008a1a4e4678b4a6118c0a099621f3f26721b6f05bb689a92250850b5
    ;;
  x86_64)
    export G1_MUJOCO_FILE=mujoco-3.3.6-linux-x86_64.tar.gz
    export G1_MUJOCO_SHA=049204172901afad251070385a6badf46d795ebe47403d093f8469557eeeab5a
    ;;
  *)
    echo "Unsupported container architecture"
    exit 1
    ;;
esac

curl --fail --location --retry 3 \
  --output "$G1_MUJOCO_FILE" \
  "https://github.com/google-deepmind/mujoco/releases/download/3.3.6/$G1_MUJOCO_FILE"

printf '%s  %s\n' "$G1_MUJOCO_SHA" "$G1_MUJOCO_FILE" | sha256sum --check -
tar -xzf "$G1_MUJOCO_FILE"
```

确认目录和库架构：

```bash
test -f /workspace/deps/mujoco-3.3.6/include/mujoco/mujoco.h
file /workspace/deps/mujoco-3.3.6/lib/libmujoco.so.3.3.6
```

建立仿真器期望的链接：

```bash
cd /workspace/unitree_mujoco/simulate
test ! -e mujoco
ln -s /workspace/deps/mujoco-3.3.6 mujoco
```

如果 `mujoco` 已存在，不要强制覆盖；先用 `readlink -f mujoco` 确认它是否已经指向上述固定版本。

## 4. 补齐 Apple Silicon 所需的 RL Lab ONNX Runtime

先看容器架构：

```bash
uname -m
```

### 4.1 `aarch64` 容器

固定提交的 RL Lab 只有 x64 runtime，必须补充官方 aarch64 包：

```bash
cd /workspace/deps
export G1_ORT_FILE=onnxruntime-linux-aarch64-1.22.0.tgz
export G1_ORT_SHA=bb76395092d150b52c7092dc6b8f2fe4d80f0f3bf0416d2f269193e347e24702

curl --fail --location --retry 3 \
  --output "$G1_ORT_FILE" \
  "https://github.com/microsoft/onnxruntime/releases/download/v1.22.0/$G1_ORT_FILE"

printf '%s  %s\n' "$G1_ORT_SHA" "$G1_ORT_FILE" | sha256sum --check -
tar -xzf "$G1_ORT_FILE" -C /workspace/unitree_rl_lab/deploy/thirdparty
```

确认：

```bash
test -f /workspace/unitree_rl_lab/deploy/thirdparty/onnxruntime-linux-aarch64-1.22.0/include/onnxruntime_cxx_api.h
file /workspace/unitree_rl_lab/deploy/thirdparty/onnxruntime-linux-aarch64-1.22.0/lib/libonnxruntime.so.1.22.0
```

### 4.2 `x86_64` 容器

RL Lab 固定提交已经包含：

```text
deploy/thirdparty/onnxruntime-linux-x64-1.22.0
```

只需验证：

```bash
test -f /workspace/unitree_rl_lab/deploy/thirdparty/onnxruntime-linux-x64-1.22.0/lib/libonnxruntime.so.1.22.0
file /workspace/unitree_rl_lab/deploy/thirdparty/onnxruntime-linux-x64-1.22.0/lib/libonnxruntime.so.1.22.0
```

### 4.3 MjLab 两种架构都必须验证

```bash
test -f /workspace/unitree_rl_mjlab/deploy/thirdparty/onnxruntime-linux-x64-1.22.0/lib/libonnxruntime.so.1.22.0
test -f /workspace/unitree_rl_mjlab/deploy/thirdparty/onnxruntime-linux-aarch64-1.22.0/lib/libonnxruntime.so.1.22.0
```

实际编译只会选择当前架构，不会混用。

## 5. 验证策略资产没有缺失

```bash
sha256sum \
  /workspace/unitree_rl_lab/deploy/robots/g1_29dof/config/policy/velocity/v0/exported/policy.onnx \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/config/policy/velocity/v0/exported/policy.onnx \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/exported/policy.onnx \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/exported/policy.onnx.data \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/params/dance1_subject2.npz
```

与 `00_verified_baseline.md` 第 4 节逐项比对。失败时不要继续。

## 6. 实施源码改造

现在完整阅读并实施 [03｜逐仓库、逐文件源码改造规格](03_source_change_spec.md)。改完后分别执行：

```bash
git -C /workspace/unitree_mujoco diff --check
git -C /workspace/unitree_rl_lab diff --check
git -C /workspace/unitree_rl_mjlab diff --check
```

三条命令都应该静默成功。不要修改 ONNX、NPZ、官方 `g1_29dof.xml` 或网格文件；新建的只有上下台阶两个 scene，其他改动应仅限规格文档列出的 C++/CMake/YAML 文件。

## 7. 编译并安装 `unitree_sdk2`

以 `unitree` 用户在容器内配置和编译：

```bash
cmake \
  -S /workspace/unitree_sdk2 \
  -B /workspace/unitree_sdk2/build \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_EXAMPLES=OFF \
  -DCMAKE_INSTALL_PREFIX=/opt/unitree_robotics

cmake --build /workspace/unitree_sdk2/build --parallel "$(nproc)"
```

安装到 `/opt` 需要 root。

现有 Ubuntu Linux 直接执行：

```bash
sudo cmake --install /workspace/unitree_sdk2/build
```

Docker 备选才退出当前容器 shell，并在 Mac Terminal 执行：

```bash
docker exec -u root \
  g1-mujoco-dev \
  cmake --install /workspace/unitree_sdk2/build
```

验证：

```bash
docker exec g1-mujoco-dev \
  test -f /opt/unitree_robotics/lib/libunitree_sdk2.a

docker exec g1-mujoco-dev \
  file /opt/unitree_robotics/lib/libddsc.so
```

`libddsc.so` 必须与容器架构一致，且是 Linux ELF。

Docker 备选重新进入开发 shell；现有 Linux 不需要这一步：

```bash
docker exec -it -u unitree \
  -e DISPLAY=:99 \
  -e LIBGL_ALWAYS_SOFTWARE=1 \
  -e XDG_RUNTIME_DIR=/tmp/runtime-unitree \
  g1-mujoco-dev bash
```

## 8. 编译 `unitree_mujoco`

```bash
cmake \
  -S /workspace/unitree_mujoco/simulate \
  -B /workspace/unitree_mujoco/simulate/build \
  -DCMAKE_BUILD_TYPE=Release

cmake --build /workspace/unitree_mujoco/simulate/build --parallel "$(nproc)"
```

目标文件：

```text
/workspace/unitree_mujoco/simulate/build/unitree_mujoco
```

## 9. 编译普通行走/下台阶控制器 `unitree_rl_lab`

```bash
cmake \
  -S /workspace/unitree_rl_lab/deploy/robots/g1_29dof \
  -B /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build \
  -DCMAKE_BUILD_TYPE=Release \
  -DUNITREE_SDK2_PREFIX=/opt/unitree_robotics

cmake --build \
  /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build \
  --parallel "$(nproc)"
```

目标文件：

```text
/workspace/unitree_rl_lab/deploy/robots/g1_29dof/build/g1_ctrl
```

Apple Silicon 若在这里仍引用 `onnxruntime-linux-x64-1.22.0`，说明没有按第 6 节完成 RL Lab CMake 架构选择，必须修正后重新配置干净的该项目 build 目录；不能混用 x64 `.so`。

## 10. 编译高速行走/台阶/舞蹈控制器 `unitree_rl_mjlab`

```bash
cmake \
  -S /workspace/unitree_rl_mjlab/deploy/robots/g1 \
  -B /workspace/unitree_rl_mjlab/deploy/robots/g1/build \
  -DCMAKE_BUILD_TYPE=Release \
  -DUNITREE_SDK2_PREFIX=/opt/unitree_robotics

cmake --build \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/build \
  --parallel "$(nproc)"
```

目标文件：

```text
/workspace/unitree_rl_mjlab/deploy/robots/g1/build/g1_ctrl
```

## 11. 编译后静态检查

```bash
file \
  /workspace/unitree_mujoco/simulate/build/unitree_mujoco \
  /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build/g1_ctrl \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/build/g1_ctrl
```

三者必须是与容器一致的 Linux ELF。

检查动态库：

```bash
ldd /workspace/unitree_mujoco/simulate/build/unitree_mujoco
ldd /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build/g1_ctrl
ldd /workspace/unitree_rl_mjlab/deploy/robots/g1/build/g1_ctrl
```

任何一行出现 `not found` 都算失败。重点应能解析：

- `/opt/unitree_robotics/lib/libddsc.so`
- `/opt/unitree_robotics/lib/libddscxx.so`
- 当前架构目录内的 `libonnxruntime.so.1.22.0`

确认 CLI 改造已经进入二进制：

```bash
/workspace/unitree_mujoco/simulate/build/unitree_mujoco --help
/workspace/unitree_rl_lab/deploy/robots/g1_29dof/build/g1_ctrl --help
/workspace/unitree_rl_mjlab/deploy/robots/g1/build/g1_ctrl --help
```

仿真器帮助中应包含 `band_target_length`、`auto_release_band`、`telemetry_interval`；两个控制器应包含 `simulation-only`、`auto-state`、`cmd-x`、`domain-id` 和 `duration`。

## 12. 明确不需要安装的内容

本任务只运行官方已提交的部署资产，以下内容都不需要：

- Isaac Sim、Isaac Lab 或完整 MJLab 训练环境；
- Python 虚拟环境、Conda、PyTorch、RSL-RL；
- NVIDIA driver、CUDA、cuDNN、TensorRT；
- ROS/ROS 2；
- `unitree_sdk2_python`；
- joystick/gamepad 驱动；
- `unitree_rl_gym`；
- 真实机器人网卡配置 `192.168.123.*`。

安装这些内容只会扩大失败面，不会帮助本次 C++ sim2sim 复现。

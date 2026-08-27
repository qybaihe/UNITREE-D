# 00｜已验证基线、仓库与文件校验

## 1. 本文档的可信范围

记录日期：2026-08-27（Asia/Shanghai）。

下面的版本、资产路径、动作维度和运行结论都来自已经在 Ubuntu 22.04 / MuJoCo 3.3.6 上完成的本地复现。目标 Mac 应复制这个**逻辑基线**，不是重新挑最新版本。上游仓库后续即使更新，也继续使用本文固定的提交。

## 2. 机器人定义：什么叫“29DoF、没有手部自由度”

使用的官方模型文件：

```text
unitree_mujoco/unitree_robots/g1/g1_29dof.xml
unitree_mujoco/unitree_robots/g1/scene_29dof.xml
```

其中有一个六维 floating base，但它不是执行器自由度；实际受控执行关节严格为 29 个：

| 分组 | 数量 | 关节 |
|---|---:|---|
| 左腿 | 6 | `left_hip_pitch_joint`, `left_hip_roll_joint`, `left_hip_yaw_joint`, `left_knee_joint`, `left_ankle_pitch_joint`, `left_ankle_roll_joint` |
| 右腿 | 6 | `right_hip_pitch_joint`, `right_hip_roll_joint`, `right_hip_yaw_joint`, `right_knee_joint`, `right_ankle_pitch_joint`, `right_ankle_roll_joint` |
| 腰 | 3 | `waist_yaw_joint`, `waist_roll_joint`, `waist_pitch_joint` |
| 左臂 | 7 | `left_shoulder_pitch_joint`, `left_shoulder_roll_joint`, `left_shoulder_yaw_joint`, `left_elbow_joint`, `left_wrist_roll_joint`, `left_wrist_pitch_joint`, `left_wrist_yaw_joint` |
| 右臂 | 7 | `right_shoulder_pitch_joint`, `right_shoulder_roll_joint`, `right_shoulder_yaw_joint`, `right_elbow_joint`, `right_wrist_roll_joint`, `right_wrist_pitch_joint`, `right_wrist_yaw_joint` |

合计 `6 + 6 + 3 + 7 + 7 = 29`。禁止切换到带灵巧手、手指或 `g1_29dof_with_hand` 一类模型。

两个最终策略配置都覆盖全部 29 个 action：

- `unitree_rl_mjlab/.../deploy.yaml` 的 `joint_ids_map` 是 `[0,1,...,28]`。
- `unitree_rl_lab/.../deploy.yaml` 使用重排后的 29 项 `joint_ids_map`，`joint_names: [.*]` 覆盖全部执行关节。

## 3. 必须使用的官方仓库与固定提交

| 仓库 | 官方地址 | 固定提交 | 用途 |
|---|---|---|---|
| `unitree_mujoco` | <https://github.com/unitreerobotics/unitree_mujoco.git> | `4134cb5dc7ff1ba7f484deda48b5274b58694519` | G1 29DoF MJCF、MuJoCo C++ 仿真器、DDS bridge |
| `unitree_sdk2` | <https://github.com/unitreerobotics/unitree_sdk2.git> | `9754cd153af3da471b0fe5f3aa535e426fb11db3` | 控制器和仿真器使用的 Unitree SDK2/CycloneDDS 预编译库 |
| `unitree_rl_lab` | <https://github.com/unitreerobotics/unitree_rl_lab.git> | `4960b84732b0c2ec593dccbfe963fda1bcd7b1e3` | 普通行走；完整 29DoF velocity policy |
| `unitree_rl_mjlab` | <https://github.com/unitreerobotics/unitree_rl_mjlab.git> | `1425b15f73bd4095f0df53709d7c389c3eb9e790` | 高速行走、台阶和 `dance1_subject2` |

仅作为排除依据、不参与最终构建：

| 仓库 | 固定提交 | 排除原因 |
|---|---|---|
| <https://github.com/unitreerobotics/unitree_rl_gym.git> | `276801e46c5d433564f24658bac64f254b7d2d4b` | 该提交中公开的 G1 部署策略为 12 个动作维度，主要覆盖下肢，不符合“完整 29 个机身自由度” |

不要使用 G1-D、比赛私有 checkpoint、第三方重训策略或带手模型替换上述资产。

## 4. 最终使用的官方策略资产

这些文件都直接存在于固定提交中，是普通 Git 文件，不需要 Git LFS：

| 用途 | 仓库内路径 | 字节数 | SHA-256 |
|---|---|---:|---|
| 普通行走 | `unitree_rl_lab/deploy/robots/g1_29dof/config/policy/velocity/v0/exported/policy.onnx` | 1,658,204 | `610c27e463a8f666aa50a06346678c00b4df3859f10b54bcc1f817c28251406f` |
| 高速行走/台阶 | `unitree_rl_mjlab/deploy/robots/g1/config/policy/velocity/v0/exported/policy.onnx` | 878,421 | `2a66ca6336eadb3c0b34b557763f3e06d01ff8fcf6260dd4cedbd69d6093fc28` |
| 舞蹈 ONNX 主文件 | `unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/exported/policy.onnx` | 14,216 | `0f1922f5b20189cc0307a8f91ac9eb655f07527805104d1653531d9e469c3231` |
| 舞蹈 ONNX 外部数据 | `unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/exported/policy.onnx.data` | 990,416 | `5ad029d789d502857ce3056c14d3235f7a2648375f12ffd8d781943b4948473c` |
| 舞蹈参考动作 | `unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/params/dance1_subject2.npz` | 11,782,402 | `7b1b491619d98d70d7c10058cdadeba6c3843841a3f7639a7775ac2001803731` |

舞蹈缺少 `.onnx.data` 或 `.npz` 任意一个都会失败，不能只复制很小的 `policy.onnx`。

`unitree_rl_lab` 还提交了 `dance_102` 和 `gangnam_style`，它们属于官方资产，但本次最终验收使用的是已经实测的 MjLab `dance1_subject2`，不要在首次迁移时扩大范围。

## 5. 外部二进制依赖与完整性

### 5.1 MuJoCo 3.3.6

官方 release：<https://github.com/google-deepmind/mujoco/releases/tag/3.3.6>

| 容器架构 | 下载文件 | 字节数 | SHA-256 |
|---|---|---:|---|
| Apple Silicon / Linux arm64 | <https://github.com/google-deepmind/mujoco/releases/download/3.3.6/mujoco-3.3.6-linux-aarch64.tar.gz> | 13,338,841 | `dd6389a008a1a4e4678b4a6118c0a099621f3f26721b6f05bb689a92250850b5` |
| Intel Mac / Linux amd64 | <https://github.com/google-deepmind/mujoco/releases/download/3.3.6/mujoco-3.3.6-linux-x86_64.tar.gz> | 13,451,991 | `049204172901afad251070385a6badf46d795ebe47403d093f8469557eeeab5a` |

不要在推荐容器路线中下载 `mujoco-3.3.6-macos-universal2.dmg`；容器需要 Linux tarball。

### 5.2 ONNX Runtime 1.22.0

官方 release：<https://github.com/microsoft/onnxruntime/releases/tag/v1.22.0>

| 容器架构 | 下载文件 | 字节数 | SHA-256 |
|---|---|---:|---|
| Linux arm64 | <https://github.com/microsoft/onnxruntime/releases/download/v1.22.0/onnxruntime-linux-aarch64-1.22.0.tgz> | 6,849,865 | `bb76395092d150b52c7092dc6b8f2fe4d80f0f3bf0416d2f269193e347e24702` |
| Linux amd64 | <https://github.com/microsoft/onnxruntime/releases/download/v1.22.0/onnxruntime-linux-x64-1.22.0.tgz> | 7,798,730 | `8344d55f93d5bc5021ce342db50f62079daf39aaafb5d311a451846228be49b3` |

固定提交的 `unitree_rl_mjlab/deploy/thirdparty/` 已同时包含 x64 和 aarch64 版。`unitree_rl_lab/deploy/thirdparty/` 只有 x64 版，所以 Apple Silicon 的 arm64 容器必须额外下载 aarch64 包，并把解压目录放到：

```text
unitree_rl_lab/deploy/thirdparty/onnxruntime-linux-aarch64-1.22.0
```

然后按 `03_source_change_spec.md` 把 RL Lab CMake 改为按架构选择。

## 6. 为什么不走原生 macOS

这不是因为 MuJoCo 不支持 Mac，而是控制链的预编译依赖不支持 Darwin：

- `unitree_sdk2/lib/` 只有 `x86_64` 和 `aarch64` 两个目录。
- `unitree_sdk2/thirdparty/lib/x86_64/libddsc.so` 是 x86-64 ELF shared object。
- `unitree_sdk2/thirdparty/lib/aarch64/libddsc.so` 是 ARM aarch64 ELF shared object。
- SDK 根 CMake 按 `CMAKE_SYSTEM_PROCESSOR` 导入这些静态/动态 Linux 库。
- 两个部署控制器链接 `libonnxruntime.so.1.22.0` 和 Linux 的 `rt`/`pthread`。

Darwin 需要 Mach-O `.dylib`/`.a`，不能链接这些 ELF 文件。单独把 MuJoCo 换成 macOS `.dmg` 无法解决 SDK/DDS/ONNX Runtime 整条链。因此目标 AI 不得把时间花在 Homebrew 原生移植上；优先使用 Mac 已有的同架构 Ubuntu 22.04 Linux，必要时才使用同架构 Linux 容器。

## 7. 已实测行为基线

以下数字用于判断迁移是否明显偏离，不要求每台 Mac 逐帧一致：

| 演示 | 已验证结果 |
|---|---|
| 普通行走 | `cmd_x=0.35`；控制约 10 秒前进约 1.98 m，侧向偏移约 0.09 m，保持直立 |
| 高速行走 | `cmd_x=0.70`；控制时段内前进到约 4.73 m；左右脚交替接触，没有观测到双脚同时离地 |
| 台阶 | 四级、每级 3.5 cm、总高 14 cm；骨盆高度由平地约 0.78 m 升到平台约 0.905–0.92 m |
| 下台阶 | RL Lab `cmd_x=0.35`、12 秒；吊带 10.2 秒释放，约 13.8–14.2 秒到第一级、约 15.1–15.3 秒越过最后一级；最终 x 约 3.93–3.95 m、z 约 0.643 m，净下降约 0.150 m。复测均无倒地，横漂有波动，双脚均未接触采样计数为 0 或 1 个瞬时点 |
| 舞蹈 | 吊带渐进卸载并在仿真时间 10.2 秒释放后，仍能完成 `dance1_subject2` 且保持直立 |

上下台阶都不是宇树公开的专用 stair policy。它们是官方通用 velocity policy 在本项目可复现台阶几何上的表现，展示时必须如实说明。

## 8. 迁移后的版本核对命令

在 Linux 容器中逐项执行：

```bash
git -C /workspace/unitree_sdk2 rev-parse HEAD
git -C /workspace/unitree_mujoco rev-parse HEAD
git -C /workspace/unitree_rl_lab rev-parse HEAD
git -C /workspace/unitree_rl_mjlab rev-parse HEAD
```

输出必须逐字符等于第 3 节的四个提交。

策略文件核验：

```bash
sha256sum \
  /workspace/unitree_rl_lab/deploy/robots/g1_29dof/config/policy/velocity/v0/exported/policy.onnx \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/config/policy/velocity/v0/exported/policy.onnx \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/exported/policy.onnx \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/exported/policy.onnx.data \
  /workspace/unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/params/dance1_subject2.npz
```

若任一 hash 不一致，先停止构建，确认 checkout、下载完整性和工作树是否误改，不要用新的 checkpoint 悄悄替代。

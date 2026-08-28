# 宇树 G1 29DoF MuJoCo：macOS 复现交接文档

这个仓库交付复现文档，以及可供 GitHub 下载/压缩提交的 [`mujuco/g1_29dof_submission`](mujuco/g1_29dof_submission) 文件集；不包含一键安装器、账号密码或编译产物。提交文件集含 29-DoF 模型、平地/上下楼梯场景、五项演示对应的官方策略资产和本地已验证源码覆盖文件，但不是三个上游仓库及 Linux 运行依赖的完整副本。目标是让另一台 Mac 上的 AI 不再重新调研选型，直接按固定版本完成大众款 G1 的完整仿真流：

| 能力 | 最终实现 | 定性 |
|---|---|---|
| 普通行走 | `unitree_rl_lab` 的 G1 29DoF velocity policy，前进指令 `0.35 m/s` | 已在现有 Linux 基线上实测 |
| 高速行走 | `unitree_rl_mjlab` 的 G1 29DoF velocity policy，前进指令 `0.70 m/s` | 已实测；不能称为跑步 |
| 上台阶 | 同一官方 velocity policy + 本项目定义的四级 MuJoCo 台阶 | 已实测；不是官方“台阶专用策略” |
| 下台阶 | `unitree_rl_lab` velocity policy + 本项目定义的四级下降场景，`0.35 m/s` | 已实测；吊带释放后完成 14 cm 下降 |
| 跳舞 | `unitree_rl_mjlab` 提交的 `dance1_subject2` policy/motion | 已实测 |
| 连续综合任务 | 一个场景中：走路 → 3.5 cm 台阶跨越 → 走路 → 12 秒官方舞蹈 | 修订版连续三轮整段实测通过；不重置、不宣称腾空跳跃 |
| 挥手/打招呼 | 不实现 | 筛选范围内没有独立官方资产，遵守“不自制”约束 |

机器人必须使用 `g1_29dof.xml`：双腿 12 + 腰 3 + 双臂 14 = 29 个机身执行关节，不包含灵巧手或任何手指自由度。

## 已确定的技术路线

不要尝试直接在 Darwin/macOS 上链接整套控制器。MuJoCo 自身有 macOS 通用版，但固定版本的 `unitree_sdk2` 只随仓库提供 Linux ELF 格式的 SDK/DDS 库，控制器也依赖 Linux ONNX Runtime。

目标 Mac 已有 Linux，因此首选路线改为：**直接在现有 Linux 中运行**。如果是 Ubuntu 22.04、CPU 架构为 `aarch64` 或 `x86_64`，并且有图形桌面，则不需要 Docker、Xvfb 或 noVNC，直接按 `01` 的“现有 Linux 快速路径”准备依赖，再按 `02`–`04` 实施。

只有现有 Linux 不是 Ubuntu 22.04、缺少可用桌面，或不方便安装系统依赖时，才使用 Docker 备选：

1. Mac 安装 Docker Desktop。
2. 使用与 Mac CPU 同架构的 Ubuntu 22.04 容器：Apple Silicon 用 `linux/arm64`，Intel 用 `linux/amd64`。
3. 仿真器与控制器在**同一个容器**内通过 `lo`、DDS domain `1` 通信。
4. MuJoCo 使用 Mesa 软件 OpenGL；Xvfb 提供虚拟显示，noVNC 把画面仅映射到 Mac 的 `127.0.0.1:6080`。
5. 不接真实机器人网卡，不启用 host networking，不安装 CUDA/Isaac Lab/ROS。

两条路线都必须保持 Linux 架构与 CPU 一致：Apple Silicon Linux 用 `aarch64/arm64`，Intel Linux 用 `x86_64/amd64`，不要在 Apple Silicon 上模拟 x86。

## 阅读顺序

请让目标 Mac 上的 AI 按以下顺序完整阅读，再开始改动：

1. [已验证基线、仓库与文件校验](docs/00_verified_baseline.md)
2. [macOS 容器架构和从零环境准备](docs/01_macos_environment.md)
3. [官方仓库下载、依赖与编译顺序](docs/02_build_from_source.md)
4. [逐仓库、逐文件源码改造规格](docs/03_source_change_spec.md)
5. [手动运行、验收和故障排查](docs/04_run_acceptance_troubleshooting.md)
6. [单场景连续任务：源码、手动运行与验收](docs/05_continuous_mission.md)
7. [给目标 Mac AI 的执行清单](docs/AI_HANDOFF.md)

## 重要边界

- 所有 Git 仓库都必须 checkout 到文档中的完整 40 位提交，不跟随 `main` 漂移。
- 只需要部署端 C++ 推理；官方策略已经提交，不需要训练，不需要 Isaac Sim/Isaac Lab/MJLab Python 环境。
- `unitree_rl_gym` 的已提交 G1 策略只有 12 个动作维度，不满足完整 29DoF，因此排除。
- 上下台阶能力都要如实表述为“官方通用行走策略在本地台阶场景上的复现”。
- `0.70 m/s` 实测没有出现双脚同时离地的腾空相，只能表述为高速行走。
- 自动状态切换只能在显式 `--simulation-only --network lo --domain-id 1` 时启用。
- 不读取、不复制、不提交任何 `local_unix.txt`、`*_unix.txt` 或 `.env` 文件。
- 本仓库当前不负责推送远端；由用户审阅后自行提交和推送。

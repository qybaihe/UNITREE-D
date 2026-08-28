# 单场景连续任务：行走 → 台阶跨越 → 行走 → 官方舞蹈

更新：2026-08-28。修订版已经在现有 Windows + WSL Ubuntu 22.04 本机连续完成三轮整段验收。目标 Mac 的 Linux 仍需按本文重新编译、实测；不把本机结果冒充目标机验收。

## 1. 交付结果与能力边界

全过程只有一个 `unitree_mujoco` 进程、一个 MjLab `g1_ctrl`、一个 `g1_29dof.xml`。四段共享连续的 MuJoCo 时间、基座位置、速度和关节状态，不重载场景、不调用 `mj_resetData`、不改 `qpos/qvel`。模型仍然只有 29 个机身执行自由度，没有手指关节。

新增场景为 [`scene_29dof_mission.xml`](../mujuco/g1_29dof_submission/scene_29dof_mission.xml)。蓝色起步区 → 橙色实体台阶 → 绿色离障区 → 紫色舞蹈区。除台阶外的彩色标记均 `contype=0 conaffinity=0`，不承担支撑。

台阶占据世界坐标 **x=2.0–2.6 m、y=-1.2–1.2 m、高 0.035 m**。使用之前上台阶的同一官方 velocity ONNX，不是官方独立的跳跃或台阶专用 checkpoint。实际动作是登上低台阶并跨下，不能表述为可控腾空跳跃。7 cm 单级测试绊倒；衔接后的 18 秒舞蹈测试曾失稳；初版 0.70 m/s 越障也出现过偶发绊倒。修订版将推理节拍对齐到仿真时间并同步跨线程动作输出，默认是 **3.5 cm 台阶、0.55 m/s 越障、官方舞蹈前 12 秒**。

## 2. 精确仓库和策略

无需再搜索策略、训练或下载新的 checkpoint。

| 内容 | 固定官方仓库 / 提交 | 仓库内相对路径 |
|---|---|---|
| 仿真、29DoF 本体 | [unitree_mujoco](https://github.com/unitreerobotics/unitree_mujoco) / `4134cb5dc7ff1ba7f484deda48b5274b58694519` | `unitree_robots/g1/g1_29dof.xml` |
| 全部行走与越障段 | [unitree_rl_mjlab](https://github.com/unitreerobotics/unitree_rl_mjlab) / `1425b15f73bd4095f0df53709d7c389c3eb9e790` | `deploy/robots/g1/config/policy/velocity/v0/exported/policy.onnx` |
| 舞蹈 | 同一个 MjLab 仓库、同一提交 | `deploy/robots/g1/config/policy/mimic/dance1_subject2/` |

velocity ONNX 的 SHA-256 必须保持 `2a66ca6336eadb3c0b34b557763f3e06d01ff8fcf6260dd4cedbd69d6093fc28`。舞蹈必须同时保留 `exported/policy.onnx`、`exported/policy.onnx.data`、`params/deploy.yaml`、`params/dance1_subject2.npz`。

独立的 `walk` 仍使用 RL Lab；但综合任务为避免两个低层控制器抢同一 DDS 通道，从第一段走路起就使用 MjLab 的完整 29DoF velocity 模型。严禁同时启动 RL Lab 和 MjLab 两个 `g1_ctrl`。

## 3. 已提供的源码，不要重新设计状态机

完整修改后的文件已放入 [`behavior_assets`](../mujuco/g1_29dof_submission/behavior_assets/)，按与上游相同的相对路径组织。它是源码覆盖集，不是一键安装器，也不能脱离官方仓库单独编译。先按 `01`、`02` 准备 Linux/SDK/ONNX Runtime 和固定版本仓库，再审阅并覆盖以下文件；已有修改须先比较，不要盲目覆盖用户工作。

MjLab 根目录对应的覆盖文件：

```text
deploy/include/param.h
deploy/include/FSM/CtrlFSM.h
deploy/include/FSM/PolicyClock.h                 # 新增，推理与仿真 tick 对齐
deploy/include/FSM/State_RLBase.h
deploy/include/isaaclab/envs/mdp/observations/observations.h
deploy/robots/g1/main.cpp
deploy/robots/g1/include/ContinuousDemo.h          # 新增，整段任务的核心
deploy/robots/g1/include/State_Mimic.h
deploy/robots/g1/src/State_RLBase.cpp
deploy/robots/g1/src/State_Mimic.cpp
```

同时保留覆盖集里已有的 CMake、键盘析构等基线修改。`param.h` 新增 `--auto-state mission`、`--hold-after`、`--mission-status-file`，动态速度通过互斥锁完整读写；`CtrlFSM` 提供原子的状态请求和实际状态查询。两个策略线程的退出标记改为原子变量，避免切换时的退出标记数据竞争。

`PolicyClock.h` 在 mission 模式以 `LowState.tick` 每 20 毫秒触发一次推理；不再让主机墙上时钟和仿真时间各自驱动一套节拍。其他模式使用单调时钟。两个状态的动作输出均先形成完整快照，再由 1 kHz FSM 发布，避免边写边读关节目标；舞蹈结束计时同样通过原子变量传递。这些是部署端时序修正，不是重训或修改 checkpoint。

`ContinuousDemo.h` 只做速度指令编排和状态切换：从 `rt/sportmodestate` 读仿真位置/速度，从 HG `rt/lowstate` 读仿真毫秒 tick 与姿态。它不发送高层 SportMode 控制命令，也不改官方策略权重。

MuJoCo 根目录对应的覆盖文件：

```text
simulate/src/param.h
simulate/src/main.cc
```

另将提交包根目录的 `scene_29dof_mission.xml` 放到上游 `unitree_robots/g1/`，与 stock `g1_29dof.xml` 及 `meshes/` 同目录。新增可视化开关 `--mission_status_file` 只读阶段文件；`--snapshot_time 27` 在当前工作目录没有同名文件时保存一次 `screenshot.png`。显示代码没有改变物理控制。

分别在对应源码目录构建，沿用 `02` 中已经配置好的 build：

```bash
cmake --build "$HOME/unitree_ws/src/unitree_mujoco/simulate/build" --parallel 4
cmake --build "$HOME/unitree_ws/official_g1_repros/unitree_rl_mjlab/deploy/robots/g1/build" --parallel 4
```

如果目标机使用了其他根目录，替换路径即可；不要复制 Windows/WSL 编译产物。控制器依赖仍是对应 CPU 架构的 Linux ONNX Runtime 1.22.0；无需 Python MuJoCo、CUDA、Isaac Lab 或模型训练。

## 4. 阶段与切换条件

| 阶段 | 控制内容 | 切换条件 |
|---|---|---|
| PREPARE | FixStand 状态 2 | 3 秒仿真时间 |
| LOAD_TRANSFER | Velocity 状态 3，速度 0 | 等待仿真 t≥11.5 秒；吊带在 10.2 秒已解除 |
| WALK_IN | 前进 0.35 m/s | 实际 x≥1.45 m |
| OBSTACLE | 前进 0.55 m/s，沿用同一 checkpoint | 实际 x≥3.10 m，给后脚留出离开台阶的余量 |
| WALK_OUT | 前进 0.35 m/s | 实际 x≥4.00 m |
| SETTLE | 平滑减速至 0 | 平面速度<0.18 m/s、roll/pitch<0.22 rad 持续 1 秒 |
| DANCE | Mimic 状态 5，官方前 12 秒 | 12 秒仿真时间；不是文件总长度 131.48 秒 |
| FINISH_BALANCE | 回到 Velocity，速度 0 | 再稳定 3 秒 |
| COMPLETE | 完成；可选持续站立 | 没有 `--hold-after` 则退出 |

前進速度的变化率限制为 0.5 m/s²；横向和偏航有小幅闭环修正。舞蹈原始状态会按当前朝向对齐参考 yaw，策略不依赖世界绝对 XY，所以在约 x=4.2 m 直接起舞，不需要将机器人搬回原点。

安全终止包括：位置反馈中断、仿真时间回退、仿真暂停超过 5 秒、路径超时、离开安全通道、状态机意外切走、基座高度<0.48 m、明显倾倒。故障会报告 `ABORT`，不能当作完成。不要在任务中按 Backspace 重置或暂停超过 5 秒。

## 5. 另一台 Linux 手动运行（两个终端）

先关掉已有的 `unitree_mujoco`/`g1_ctrl`，只开一对仿真器和控制器。以下示例假设 `unitree_ws` 位于当前 Linux 用户的主目录。第一次可以先不使用截图和阶段文件；纯控制功能不依赖它们。

终端 A：先只执行以下三行，为本轮新建独立预览目录，把打印的绝对路径复制给终端 B：

```bash
mission_view=$(mktemp -d "$HOME/g1-mission-view-XXXXXX")
printf '%s\n' "$mission_view"
cd "$mission_view"
```

先在终端 B 启动下述控制器，让它等待连接；随后回到终端 A 启动仿真器：

```bash
"$HOME/unitree_ws/src/unitree_mujoco/simulate/build/unitree_mujoco" \
  -i 1 -n lo -r g1 -s scene_29dof_mission.xml -t 1 -e 1 \
  --band_length 0.5 --band_target_length 2.1 \
  --band_ramp_start 6.0 --band_ramp_duration 4.0 \
  --auto_release_band 10.2 --telemetry_interval 0.02 \
  --mission_status_file "$mission_view/phase.txt" --snapshot_time 27
```

终端 B：在启动仿真器前先运行此命令，它会等待仿真连接。综合任务要求新仿真、基座接近原点，不能让没有控制器的仿真先跑很久。

```bash
# 将此路径换成终端 A 实际打印的那个路径，不要新建第二个。
mission_view=/home/YOUR_LINUX_USER/g1-mission-view-XXXXXX

"$HOME/unitree_ws/official_g1_repros/unitree_rl_mjlab/deploy/robots/g1/build/g1_ctrl" \
  --simulation-only --network lo --domain-id 1 \
  --auto-state mission --duration 12 --hold-after \
  --mission-status-file "$mission_view/phase.txt"
```

手动双终端模式中，退出时应停止这两个终端里的进程。移除 `--hold-after` 可以有限时验收，但控制器退出后仍要关闭终端 A 的仿真器。更方便的受控启动可复用本机 `run_demo.sh` 的进程管理逻辑，但这不是安装步骤。

Mac 的 Linux 不应照搬 Windows 的 NVIDIA Mesa 适配器变量。按已有 Linux OpenGL 配置运行；CPU 策略推理足够。若机器不足以实时模拟，先检查帧率/实时比，不能用修改仿真速度的方式冒充已通过的部署。

## 6. 本机启动与验收记录

Windows PowerShell：

```powershell
cd C:\Users\xinqi\Projects\Mujuco
.\run_g1_demo.cmd mission       # 12 秒舞蹈，完整结束后关闭
.\run_g1_demo.cmd mission-live  # 同样流程，结束后保持站立，窗口不关闭
.\verify_g1_mission.ps1          # 检查最新完整运行的日志
```

双击启动器选择 8 等价于 `mission-live`。原 `showcase` 仍然是几个独立窗口的串播，不要用它代替本功能。两种 mission 模式的第二个参数只改变舞蹈片段长度；默认 12 秒已经实测，任意延长不保证稳定。

代表性验收（WSL 日志目录 `/home/xinqi/unitree_ws/g1_hackathon/logs/`）：

| 日志前缀 | 完成仿真时间 | 最终基座位置 x/y/z | 舞蹈时长 | 最小高度 / 最大倾角 |
|---|---|---|---|---|
| `20260828_182511_mission` | 38.730 s | 4.193 / -0.198 / 0.784 m | 12.024 s | 0.693 m / 15.40° |
| `20260828_182554_mission` | 38.662 s | 4.231 / -0.143 / 0.783 m | 12.038 s | 0.694 m / 15.66° |
| `20260828_182634_mission` | 37.988 s | 4.181 / -0.227 / 0.784 m | 12.040 s | 0.694 m / 15.42° |

第二轮 1836 条遥测，首次脚与台阶的受力接触在 17.266 秒（吊带解除后）；相邻位置样本最大位移约 0.0189 m。三次均完整到达 `COMPLETE` 并站稳，越障段没有双脚同时无接触采样，**不声称有腾空跳跃能力**。早期成功日志 `181130`、`181458` 以及失败日志 `182021_mission-live` 均保留；这些属于修订前版本，不能当作最终同步版本的重复性证据。

另外对旧入口做了回归运行：`20260828_182833_fast`（10 秒）、`20260828_182935_dance`（18 秒），均完成；吊带释放后最小基座高度分别约 0.77 m、0.67 m。独立 fast 没有路径闭环，本轮有明显偏航，不应把它等同于综合任务的定向路线。

目标机验收应重新检查：阶段顺序、实体台阶脚接触、x 阈值、12 秒舞蹈、最终站稳、吊带始终解除、时间连续及无 `ABORT`/数值警告。看到彩色场景或截图不等于通过动作验收。

# 宇树 G1 29DoF MuJoCo 黑客松复现（本机交付）

## 已完成范围

目标模型严格使用大众款 G1 的 **29 个机身自由度**：双腿 12 + 腰部 3 + 双臂 14；没有灵巧手或手部关节。当前一键流程包括：

| 演示 | 实现来源 | 当前结论 |
|---|---|---|
| 行走 | `unitree_rl_lab` 官方 29DoF velocity policy | 已复现，默认前进指令 0.35 m/s；本机直行表现更好 |
| 高速行走 | `unitree_rl_mjlab` 官方 velocity policy | 已复现，默认 0.70 m/s；接触数据没有腾空相，不能严谨称为跑步 |
| 上台阶 | 官方 velocity policy + 本地 MuJoCo 四级台阶场景 | 已复现；4 × 3.5 cm，总高 14 cm |
| 跳舞 | `unitree_rl_mjlab` 官方 `dance1_subject2` policy/motion | 已复现 |
| 挥手/打招呼 | 官方公开仓库未找到独立的 29DoF 资产 | 按要求不自制、不提供 |

上台阶不是宇树单独发布的“台阶专用策略”。这里是在 `unitree_mujoco` 官方 G1 模型上增加可复现台阶几何，并复用官方通用行走策略完成登阶。这样能用于黑客松演示，但不会冒充官方专用能力。

## 最快启动方式（Windows）

在 `C:\Users\xinqi\Projects\Mujuco` 双击 `run_g1_demo.cmd`，再输入编号；或在 PowerShell 中运行：

```powershell
cd C:\Users\xinqi\Projects\Mujuco
.\run_g1_demo.cmd walk
.\run_g1_demo.cmd fast
.\run_g1_demo.cmd stairs
.\run_g1_demo.cmd dance
.\run_g1_demo.cmd showcase
.\run_g1_demo.cmd check
```

第二个参数可覆盖单项演示时长（1–300 秒），例如：

```powershell
.\run_g1_demo.cmd dance 30
```

`showcase` 会按行走、高速行走、台阶、舞蹈依次运行。每一项都会新开 MuJoCo 窗口并在结束后自动关闭。按 `Ctrl+C` 可提前停止。

## WSL 直接启动

```bash
/home/xinqi/unitree_ws/g1_hackathon/verify_install.sh
/home/xinqi/unitree_ws/g1_hackathon/run_demo.sh walk
/home/xinqi/unitree_ws/g1_hackathon/run_demo.sh stairs
/home/xinqi/unitree_ws/g1_hackathon/run_demo.sh dance 30
```

## 仓库筛选结果

- `unitree_mujoco`：官方 MuJoCo G1 29DoF 模型、DDS 仿真器，作为仿真底座。
- `unitree_rl_mjlab`：官方完整 29DoF velocity 与 `dance1_subject2` 提交资产，用于高速行走、台阶和舞蹈。
- `unitree_rl_lab`：官方完整 29DoF velocity/dance 部署代码；本机 0.35 m/s 直行优于 MJLab 对应低速表现，因此用于普通行走。
- `unitree_rl_gym`：G1 已提交策略只有 12 个动作维度（主要是下肢），不符合“完整 29DoF”筛选条件，因此未作为最终方案。
- 未纳入带灵巧手的 `g1_29dof_with_hand`、G1-D、比赛私有资产或非宇树官方仓库。

本地固定的官方提交：

- `unitree_mujoco`: `4134cb5...`
- `unitree_rl_mjlab`: `1425b15...`
- `unitree_rl_lab`: `4960b847...`
- `unitree_rl_gym`: `276801e4...`

## 实测验收依据

- 普通行走：最终 Windows 一键入口测试中，0.35 m/s 指令约 10 秒前进 1.98 m、侧向偏移约 0.09 m，并保持直立。
- 高速行走：0.70 m/s 测试在控制时段内前进到约 4.73 m；左右脚交替支撑，没有同时离地记录，因此标作高速行走。
- 台阶：骨盆高度由平地约 0.78 m 上升到平台约 0.905–0.92 m，与 14 cm 总台阶高度吻合；默认在登上平台后结束，避免继续前冲绊倒。
- 舞蹈：吊带逐步卸载并释放后仍完成官方动作，控制时段内保持直立。

运行日志保存在：

```text
/home/xinqi/unitree_ws/g1_hackathon/logs/
```

模拟器日志每 0.1 秒记录基座位置、姿态、速度和左右脚接触，可用于现场验收。

## 安全边界

- 一键入口将模拟器和控制器都固定到 `lo`，DDS domain 固定为 `1`。
- 控制器的自动播放必须显式带 `--simulation-only`，否则会拒绝启动。
- 脚本拒绝 root、拒绝与已有 `unitree_mujoco`/`g1_ctrl` 进程冲突，只清理由它自己启动的精确 PID。
- 吊带不是永久承重：启动后会逐渐放长并自动释放，验收的是卸载后的策略表现。
- 本流程不会连接真实机器人或物理网卡，也不需要读取任何账号密码文件。

## 关于“跑步”和“打招呼”

当前宇树公开仓库中没有找到可直接提交复现的、大众款 G1 完整 29DoF 专用跑步 checkpoint。0.70 m/s 的实测接触序列没有腾空相，所以本交付不会把它包装成跑步。

同样，所筛选的四个官方仓库中没有独立的 `wave`、`hello` 或 `greet` 策略/动作资产。按项目约定不自行编排挥手。

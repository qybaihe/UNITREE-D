# 04｜手动运行、验收和故障排查

## 1. 每次演示前检查

若使用现有 Ubuntu 22.04 图形桌面，直接在 Linux Terminal 运行本章命令，不需要 Xvfb/noVNC。只有 Docker 备选才按 `01_macos_environment.md` 启动 Xvfb、Openbox、x11vnc 和 websockify。

Docker 备选进入容器开发 shell：

```bash
docker exec -it -u unitree \
  -e DISPLAY=:99 \
  -e LIBGL_ALWAYS_SOFTWARE=1 \
  -e XDG_RUNTIME_DIR=/tmp/runtime-unitree \
  g1-mujoco-dev bash
```

在容器内执行：

```bash
pgrep -a unitree_mujoco || true
pgrep -a g1_ctrl || true
```

两条都不应列出旧进程。若存在，先确认是不是本次 shell 自己启动的精确 PID；不要用宽泛的 `pkill -f unitree` 清理未知进程。

三个二进制必须存在且可执行：

```bash
test -x /workspace/unitree_mujoco/simulate/build/unitree_mujoco
test -x /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build/g1_ctrl
test -x /workspace/unitree_rl_mjlab/deploy/robots/g1/build/g1_ctrl
```

## 2. 通用仿真器参数

五个演示都使用以下安全与吊带参数：

```text
-i 1                    DDS domain 1
-n lo                   仅容器 loopback
-r g1                   大众款 G1
-t 1                    unitree_hg IDL
-e 1                    启用虚拟吊带
--band_length 0.5       初始承重
--band_target_length 2.1
--band_ramp_start 6.0   仿真时间 6 秒开始渐进卸载
--band_ramp_duration 4.0
--auto_release_band 10.2
--telemetry_interval 0.1
```

控制器应在仿真器之后立即启动；自动 FixStand 需要 3–4 秒，吊带在仿真时间 6 秒才开始卸载。不要启动仿真器后停留数秒再慢慢输入控制器命令。建议提前把本章对应命令准备好，由 AI 连续执行。

## 3. 普通行走：RL Lab 0.35 m/s

在同一个容器 shell 中逐行执行：

```bash
export G1_STAMP="$(date +%Y%m%d_%H%M%S)"
export G1_SIM_LOG="/logs/${G1_STAMP}_walk_sim.log"
export G1_CTRL_LOG="/logs/${G1_STAMP}_walk_ctrl.log"

cd /workspace/unitree_mujoco/simulate/build
./unitree_mujoco \
  -i 1 -n lo -r g1 -s scene_29dof.xml -t 1 -e 1 \
  --band_length 0.5 \
  --band_target_length 2.1 \
  --band_ramp_start 6.0 \
  --band_ramp_duration 4.0 \
  --auto_release_band 10.2 \
  --telemetry_interval 0.1 \
  >"$G1_SIM_LOG" 2>&1 &
export G1_SIM_PID=$!

cd /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build
./g1_ctrl \
  --simulation-only --network lo --domain-id 1 \
  --auto-state velocity \
  --cmd-x 0.35 --cmd-y 0 --cmd-yaw 0 \
  --duration 10 \
  2>&1 | tee "$G1_CTRL_LOG"

kill -TERM "$G1_SIM_PID" 2>/dev/null || true
wait "$G1_SIM_PID" 2>/dev/null || true
unset G1_SIM_PID
```

`--duration 10` 是进入 velocity state 后的时长，前面另有约 4 秒 FixStand。

## 4. 高速行走：MjLab 0.70 m/s

```bash
export G1_STAMP="$(date +%Y%m%d_%H%M%S)"
export G1_SIM_LOG="/logs/${G1_STAMP}_fast_sim.log"
export G1_CTRL_LOG="/logs/${G1_STAMP}_fast_ctrl.log"

cd /workspace/unitree_mujoco/simulate/build
./unitree_mujoco \
  -i 1 -n lo -r g1 -s scene_29dof.xml -t 1 -e 1 \
  --band_length 0.5 \
  --band_target_length 2.1 \
  --band_ramp_start 6.0 \
  --band_ramp_duration 4.0 \
  --auto_release_band 10.2 \
  --telemetry_interval 0.1 \
  >"$G1_SIM_LOG" 2>&1 &
export G1_SIM_PID=$!

cd /workspace/unitree_rl_mjlab/deploy/robots/g1/build
./g1_ctrl \
  --simulation-only --network lo --domain-id 1 \
  --auto-state velocity \
  --cmd-x 0.70 --cmd-y 0 --cmd-yaw 0 \
  --duration 10 \
  2>&1 | tee "$G1_CTRL_LOG"

kill -TERM "$G1_SIM_PID" 2>/dev/null || true
wait "$G1_SIM_PID" 2>/dev/null || true
unset G1_SIM_PID
```

展示名称必须写“高速行走”，不能写“跑步”。验收日志若没有双脚同时离地的 frame，就没有 flight phase。

## 5. 上台阶：MjLab velocity + 四级场景

```bash
export G1_STAMP="$(date +%Y%m%d_%H%M%S)"
export G1_SIM_LOG="/logs/${G1_STAMP}_stairs_sim.log"
export G1_CTRL_LOG="/logs/${G1_STAMP}_stairs_ctrl.log"

cd /workspace/unitree_mujoco/simulate/build
./unitree_mujoco \
  -i 1 -n lo -r g1 -s scene_29dof_stairs.xml -t 1 -e 1 \
  --band_length 0.5 \
  --band_target_length 2.1 \
  --band_ramp_start 6.0 \
  --band_ramp_duration 4.0 \
  --auto_release_band 10.2 \
  --telemetry_interval 0.1 \
  >"$G1_SIM_LOG" 2>&1 &
export G1_SIM_PID=$!

cd /workspace/unitree_rl_mjlab/deploy/robots/g1/build
./g1_ctrl \
  --simulation-only --network lo --domain-id 1 \
  --auto-state velocity \
  --cmd-x 0.70 --cmd-y 0 --cmd-yaw 0 \
  --duration 10 \
  2>&1 | tee "$G1_CTRL_LOG"

kill -TERM "$G1_SIM_PID" 2>/dev/null || true
wait "$G1_SIM_PID" 2>/dev/null || true
unset G1_SIM_PID
```

默认时长在机器人登上 landing 后结束，避免继续冲出平台。不要为追求更高台阶随意改成 10 cm/级；本策略已经验证的是保守的 3.5 cm/级、总高 14 cm。

## 6. 下台阶：RL Lab velocity + 四级下降场景

下楼使用直行表现更好的 RL Lab velocity policy，速度 `0.35 m/s`、控制时长 12 秒。场景入口放在 `x=1.50 m`，确保机器人在吊带 10.2 秒释放之后才进入第一级。

```bash
export G1_STAMP="$(date +%Y%m%d_%H%M%S)"
export G1_SIM_LOG="/logs/${G1_STAMP}_downstairs_sim.log"
export G1_CTRL_LOG="/logs/${G1_STAMP}_downstairs_ctrl.log"

cd /workspace/unitree_mujoco/simulate/build
./unitree_mujoco \
  -i 1 -n lo -r g1 -s scene_29dof_downstairs.xml -t 1 -e 1 \
  --band_length 0.5 \
  --band_target_length 2.1 \
  --band_ramp_start 6.0 \
  --band_ramp_duration 4.0 \
  --auto_release_band 10.2 \
  --telemetry_interval 0.1 \
  >"$G1_SIM_LOG" 2>&1 &
export G1_SIM_PID=$!

cd /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build
./g1_ctrl \
  --simulation-only --network lo --domain-id 1 \
  --auto-state velocity \
  --cmd-x 0.35 --cmd-y 0 --cmd-yaw 0 \
  --duration 12 \
  2>&1 | tee "$G1_CTRL_LOG"

kill -TERM "$G1_SIM_PID" 2>/dev/null || true
wait "$G1_SIM_PID" 2>/dev/null || true
unset G1_SIM_PID
```

固定场景的四个落差边界是 `x=1.50/1.95/2.40/2.85 m`，顶面依次为 `z=0/-0.035/-0.070/-0.105/-0.140 m`。不要让机器人倒着走，也不要修改官方 G1 初始根节点。

## 7. 官方舞蹈：MjLab `dance1_subject2`

```bash
export G1_STAMP="$(date +%Y%m%d_%H%M%S)"
export G1_SIM_LOG="/logs/${G1_STAMP}_dance_sim.log"
export G1_CTRL_LOG="/logs/${G1_STAMP}_dance_ctrl.log"

cd /workspace/unitree_mujoco/simulate/build
./unitree_mujoco \
  -i 1 -n lo -r g1 -s scene_29dof.xml -t 1 -e 1 \
  --band_length 0.5 \
  --band_target_length 2.1 \
  --band_ramp_start 6.0 \
  --band_ramp_duration 4.0 \
  --auto_release_band 10.2 \
  --telemetry_interval 0.1 \
  >"$G1_SIM_LOG" 2>&1 &
export G1_SIM_PID=$!

cd /workspace/unitree_rl_mjlab/deploy/robots/g1/build
./g1_ctrl \
  --simulation-only --network lo --domain-id 1 \
  --auto-state dance \
  --duration 18 \
  2>&1 | tee "$G1_CTRL_LOG"

kill -TERM "$G1_SIM_PID" 2>/dev/null || true
wait "$G1_SIM_PID" 2>/dev/null || true
unset G1_SIM_PID
```

`dance` state 必须解析到 MjLab 的 state id `5`，并读取：

```text
config/policy/mimic/dance1_subject2/exported/policy.onnx
config/policy/mimic/dance1_subject2/exported/policy.onnx.data
config/policy/mimic/dance1_subject2/params/dance1_subject2.npz
```

## 8. 中断和异常后的精确清理

如果在控制器运行时按 `Ctrl+C`，先记录自己启动的 `G1_SIM_PID`，然后只终止它：

```bash
if test -n "${G1_SIM_PID:-}" && kill -0 "$G1_SIM_PID" 2>/dev/null; then
  kill -TERM "$G1_SIM_PID"
  wait "$G1_SIM_PID" 2>/dev/null || true
fi
unset G1_SIM_PID
```

如果 shell 已丢失 PID，先只读查看：

```bash
pgrep -a -x unitree_mujoco
pgrep -a -x g1_ctrl
```

只有确认显示的是本容器、本次演示的唯一进程后，才对那个精确数字 PID 执行 `kill -TERM PID`。不要使用 `killall` 或模糊匹配。

## 9. 每项演示的通用日志检查

确认 G1 29 actuator 和 HG IDL：

```bash
grep -E "Using unitree_hg|actuator|joint" "$G1_SIM_LOG" | head -n 80
```

确认吊带完整卸载：

```bash
grep -E "Elastic band load-transfer|automatically released" "$G1_SIM_LOG"
```

必须按顺序看到：

```text
ramp started at simulation time 6...
ramp completed at simulation time 10...
automatically released at simulation time 10.2...
```

确认 telemetry 持续输出：

```bash
grep "\[telemetry\]" "$G1_SIM_LOG" | head -n 3
grep "\[telemetry\]" "$G1_SIM_LOG" | tail -n 3
```

确认控制器走了自动安全路径：

```bash
grep -E "Simulation automation enabled|Automated state|duration complete" "$G1_CTRL_LOG"
```

## 10. 验收标准

### 10.1 安全验收（四项都必须通过）

- 仿真器命令含 `-n lo -i 1 -t 1`。
- 控制器命令含 `--simulation-only --network lo --domain-id 1`。
- 容器没有 `--network host`、`--privileged` 或真实设备挂载。
- 自动命令在改成 `eth0` 或 domain `0` 后会在启动控制循环前拒绝运行。

### 10.2 模型验收

- scene 是 `scene_29dof.xml`、`scene_29dof_stairs.xml` 或 `scene_29dof_downstairs.xml`；两个台阶 scene 都 include `g1_29dof.xml`。
- 控制器标题为 `G1-29dof Controller`。
- 不存在 hand/finger actuator；策略 action 映射为 29 项。

### 10.3 姿态与倒地检测

一个简单的失败门槛：吊带释放后的 pelvis/base `z` 不应持续低于 `0.50 m`。可用下面的只读检查扫描日志：

```bash
awk '
  /\[telemetry\]/ {
    t = z = ""
    for (i = 1; i <= NF; i++) {
      if ($i ~ /^t=/) { split($i, a, "="); t = a[2] }
      if ($i ~ /^z=/) { split($i, a, "="); z = a[2] }
    }
    if (t >= 10.2 && z < 0.50) bad++
  }
  END { print "post-release low-z samples:", bad + 0 }
' "$G1_SIM_LOG"
```

期望为 0；偶发单点先看画面和相邻样本，持续低 z 才判定倒地。

### 10.4 普通行走

- `cmd_x=0.35`，`cmd_y=0`，`cmd_yaw=0`。
- 吊带释放后仍直立并继续向 `+x` 前进。
- 参考基线是 10 秒控制约前进 1.98 m、横向约 0.09 m；Mac 软件渲染造成时序差异时不要求精确相等，但不能原地踏步、持续自转或横向漂移大于前进量。

### 10.5 高速行走

- `cmd_x=0.70`；明显比普通行走快。
- 左右脚接触交替。
- 检查双脚同时离地样本：

  ```bash
  grep "\[telemetry\]" "$G1_SIM_LOG" \
    | grep "left_contact=0 right_contact=0" \
    | head
  ```

  已验证基线没有这样的 flight-phase 样本，因此标题只能是高速行走。若某台机器偶发一两个采样也不能据此宣称稳定跑步。

### 10.6 上台阶

- 画面能看到四次等高上升和 landing。
- 机器人越过第一级前缘约 `x=1.2 m`，最终到达平台。
- 平地 pelvis/base 高度约 0.78 m，平台约 0.905–0.92 m；增量接近场景总高 0.14 m。
- 没有穿透台阶、绕过台阶或靠永久吊带拉上去；10.2 秒后吊带必须已释放。

### 10.7 下台阶

- 使用 RL Lab、`cmd_x=0.35`、12 秒；场景必须是 `scene_29dof_downstairs.xml`。
- 吊带 10.2 秒释放后，机器人在约 14.2 秒才到达第一级入口。
- 越过最后一级 `x=2.85 m` 后，基座高度应由约 0.793 m 降到约 0.64–0.66 m，下降约 0.14–0.15 m。
- 释放后不应出现 `z < 0.50 m` 的持续倒地样本，也不应依靠吊带完成下降。
- 已验证的两次 12 秒基线最终约为 `(3.925, -0.032, 0.643) m` 和 `(3.951, 0.930, 0.643) m`，最低 z 约 0.601–0.605 m；两次均完成且不倒。横漂存在运行间波动，双脚均未接触采样计数分别为 0 和 1 个瞬时点，所以验收以“下完并保持直立”为主，不宣称确定性直线或稳定腾空。

### 10.8 舞蹈

- 控制器日志显示 `Automated state: dance`。
- 三个 dance1 文件 hash 正确并全部可读。
- 10.2 秒后吊带已释放，机器人仍完成明显的全身 mimic 动作并保持直立。
- 不把该动作描述成挥手或打招呼。

## 11. 常见故障及直接处理

| 现象 | 最可能原因 | 直接检查/处理 |
|---|---|---|
| macOS 链接时报 `file format not recognized` / `unknown file type` | 误走原生 Darwin | 停止原生路线；回到 Ubuntu 同架构容器。Unitree 库是 Linux ELF |
| `Unitree SDK library for the architecture is not found` | 容器架构不对或 checkout 不完整 | `uname -m`，检查 `unitree_sdk2/lib/{aarch64|x86_64}`；不要在 arm64 容器强行找 x64 |
| RL Lab arm64 CMake 仍找 x64 ORT | CMake 未按架构改，或旧 cache | 实施 `03` 的 `ONNXRUNTIME_DIR` 条件；只清理该控制器精确的 `build/` 后重新配置 |
| `libonnxruntime.so.1.22.0: cannot open` | RPATH 缺失/指错架构 | `ldd g1_ctrl`；确认 `CMAKE_BUILD_RPATH` 含当前 `ONNXRUNTIME_DIR/lib` |
| `libddsc.so` / `libddscxx.so` not found | SDK 未安装到 `/opt` 或 RPATH 缺失 | 检查 `/opt/unitree_robotics/lib` 与控制器/仿真器 `ldd` |
| `GLFW error`、`DISPLAY` 为空 | Xvfb 未启动或 exec 没传环境 | `pgrep -a Xvfb`；使用 `DISPLAY=:99`，重新跑 `glxinfo -B` |
| noVNC 页面打不开 | websockify 没启动或 6080 冲突 | 容器内 `ss -ltnp`；Mac `docker port g1-mujoco-dev 6080` |
| noVNC 黑屏但页面连上 | Openbox/Xvfb 顺序不对 | 确认四个进程都在；先 Xvfb，再 Openbox/x11vnc/websockify |
| 仿真器和控制器互相看不到 | interface/domain 不一致，或分成两个容器 | 两边都用 `lo`/1，并放在同一个容器；不要试图跨容器使用各自的 `lo` |
| G1 一开始就摔 | 控制器启动太晚、FixStand 未完成、吊带参数错 | 仿真器后立即启动控制器；核对 0.5→2.1、6 s、4 s、10.2 s |
| 下楼时仍被吊带承重 | 台阶入口太靠前或速度过高 | 保持入口 `x=1.50 m`、RL Lab `0.35 m/s`；从日志确认首次 `x>=1.50` 晚于 10.2 s |
| 机器人一直悬空 | 没启用 ramp/release，或 CLI 没进入二进制 | `unitree_mujoco --help` 和 band 日志；确认在 CLI 解析后赋 `elastic_band.length_` |
| 舞蹈加载失败或形状错误 | 缺 `.onnx.data`/`.npz` | 按 baseline 的五个 hash 重新核对；不能只看主 ONNX |
| 有速度指令却不走 | observation 仍读 joystick | 检查 `use_fixed_velocity_command` 和 `observations.h` 二选一分支 |
| 自动状态参数被接受在 `eth0` | 安全门实现错误 | 立即停止；修复 `simulation_only => network==lo && domain==1` 后再运行 |
| finite demo 退出 segfault/hang | FSM/keyboard 线程析构竞态 | 核对先 reset FSM thread、再清 states；keyboard join；one-shot 最后 `_Exit(0)` |
| 画面很慢 | llvmpipe 分辨率过高 | Xvfb 改为 1280×720；关闭多余窗口；增加 Docker CPU/内存，不装 CUDA |

## 12. 最终证据包

目标 Mac AI 完成后应保留并报告：

- `uname -m`、`docker info` 架构；
- 四个仓库 `rev-parse HEAD`；
- 五个策略 SHA-256；
- 三个二进制 `file` 和 `ldd` 无 `not found`；
- 五项演示各一组 simulator/controller 日志；
- 吊带 start/complete/release 三条消息；
- 普通行走最终 x/y/z；
- 台阶前后 z 和最终 x；
- 下台阶四个边界的到达时间、最终 x/y/z、释放后最低 z；
- 高速行走 contact 结论；
- 舞蹈释放吊带后保持直立的画面或日志证据。

只有这些证据完整，才算“在另一台 Mac 从零复现成功”。

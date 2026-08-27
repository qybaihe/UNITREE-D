# 运行入口

两个平台各一个入口脚本，都在本目录：

| 平台 | 双击 | 命令行 |
|---|---|---|
| macOS | `run_mac.command` | `bash run/run_mac.command view` / `demo` |
| Windows | `run_windows.bat` | `run\run_windows.bat view` / `demo` |

首次运行会在 `run/.venv` 里建一个虚拟环境并装 `mujoco`（国内自动走清华源，失败回退官方源）。
`run/.venv` 已在 `.gitignore` 里，不会进仓库。

---

## 两种模式

### [1] 本机查看模型　—— 不需要 Docker

直接用本机 MuJoCo 打开 [`mujuco/g1_29dof_submission`](../mujuco/g1_29dof_submission) 里的模型和三个场景：

| 选项 | 场景 |
|---|---|
| 1 | `scene_29dof.xml` 平地 —— 正常走步 / 快走 / 跳舞 |
| 2 | `scene_29dof_stairs.xml` 上台阶 —— 四级、每级 3.5 cm、总高 14 cm |
| 3 | `scene_29dof_downstairs.xml` 下台阶 —— 四级下降、总降 14 cm |
| 4 | `g1_29dof.xml` 仅本体 —— 29 个执行关节，无灵巧手 |

查看器里：左键旋转 · 右键平移 · 滚轮缩放 · 空格暂停 · Esc 退出。

**这一步没有控制器接管，机器人会在重力下自然倒下——是预期行为，不是模型坏了。**
要看它站着走路，用模式 [2]。

macOS 上查看器必须跑在 `mjpython` 里（Cocoa 要求主线程），脚本已经处理；手动跑的话：

```bash
run/.venv/bin/mjpython run/_view_model.py
```

只校验模型能不能加载、不开窗口：

```bash
run/.venv/bin/python run/_view_model.py --scene scene_29dof.xml --check
```

### [2] 完整演示　—— 需要 Linux 容器

控制器是 Linux ELF（`unitree_sdk2` 的 DDS 库 + ONNX Runtime），macOS 和 Windows 都不能原生链接，
必须跑在 Ubuntu 22.04 容器里。容器名固定 `g1-mujoco-dev`。

- **macOS**：推荐 colima（Apache-2.0、免费、不需要管理员密码，`docker` CLI 完全一样）
  ```bash
  brew install colima docker docker-compose
  ```
- **Windows**：Docker Desktop + WSL 2 后端。容器架构跟宿主 CPU 一致，Intel/AMD 用 `linux/amd64`。

**容器架构必须与宿主 CPU 一致**：Apple Silicon 用 `aarch64/arm64`，Intel 用 `x86_64/amd64`，
不要在 Apple Silicon 上模拟 x86。

环境从零搭建的完整步骤：

1. [`docs/01_macos_environment.md`](../docs/01_macos_environment.md) —— 容器与显示栈
2. [`docs/02_build_from_source.md`](../docs/02_build_from_source.md) —— 下载、依赖与编译顺序
3. [`docs/03_source_change_spec.md`](../docs/03_source_change_spec.md) —— 逐文件源码改造规格
4. [`docs/04_run_acceptance_troubleshooting.md`](../docs/04_run_acceptance_troubleshooting.md) —— 运行与验收

容器就绪后，脚本会自动启动容器、拉起显示栈、跑演示、并打印遥测分析。
画面在 <http://127.0.0.1:6080/vnc.html?autoconnect=true&resize=scale>。

---

## 手动命令（不想用脚本时）

拉显示栈——**容器每次重启后都要跑一次**，分辨率固定 1280×720：

```bash
docker exec -d -u unitree -e DISPLAY=:99 -e XDG_RUNTIME_DIR=/tmp/runtime-unitree g1-mujoco-dev bash -lc 'bash /workspace/start_display.sh'
```

跑演示（`walk | fast | stairs | dance`，第二个参数是墙钟秒数）：

```bash
docker exec -u unitree -e DISPLAY=:99 -e LIBGL_ALWAYS_SOFTWARE=1 -e XDG_RUNTIME_DIR=/tmp/runtime-unitree g1-mujoco-dev bash /workspace/run_demo.sh walk 40
```

下台阶不在 `run_demo.sh` 的分支里，直接调：

```bash
docker exec -u unitree -e DISPLAY=:99 -e LIBGL_ALWAYS_SOFTWARE=1 -e XDG_RUNTIME_DIR=/tmp/runtime-unitree g1-mujoco-dev bash -lc 'cd /workspace/unitree_mujoco/simulate/build && ./unitree_mujoco -i 1 -n lo -r g1 -s scene_29dof_downstairs.xml -t 1 -e 1 --band_length 0.5 --band_target_length 2.1 --band_ramp_start 6.0 --band_ramp_duration 4.0 --auto_release_band 10.2 --telemetry_interval 0.1 > /logs/ds_sim.log 2>&1 & cd /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build && ./g1_ctrl --simulation-only --network lo --domain-id 1 --auto-state velocity --cmd-x 0.35 --cmd-y 0 --cmd-yaw 0 --duration 20'
```

分析遥测：

```bash
docker exec g1-mujoco-dev bash -lc 'python3 /logs/analyze.py $(ls -t /logs/*_walk_sim.log | head -1)'
```

---

## 三个会坑人的点

1. **`--duration N` 从进程启动算起**，其中约 10 s 是 DDS 连接 + FixStand 站稳。`walk 22` 只有约
   6 秒真在走，之后转 Passive 倒地——那不是策略问题。要看步态给 **40** 以上。
2. **别在跑仿真时同时截图或录屏。** llvmpipe 软件渲染抢 CPU 会把步态跑坏；把 MuJoCo 窗口拉大到
   1822×720 也会。判定"策略回归"之前，先用默认窗口、单独重跑一遍。
3. **`meshes/` 不能动。** `g1_29dof.xml` 按相对路径读取 `meshes/*.STL`，目录结构和文件名大小写
   都要保留。只挑单个 XML 拷走会打不开。

## 安全边界

脚本只会用文档里已验证的仿真参数启动，且**始终带着安全门**：
`--simulation-only --network lo --domain-id 1`。

这三个参数不是装饰——控制器在 `eth0` 或 domain `0` 下会在进入控制循环前拒绝运行。
不要为了连真机去掉它们；真机控制应当建立独立的程序和放行流程，见
[`custom/README.md`](../custom/README.md) 的边界条款。

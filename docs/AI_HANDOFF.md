# 给目标 Mac/Linux AI 的执行清单

## 任务

在目标 Mac 已有的 Linux 中，从零复现大众款宇树 G1 的 MuJoCo 29DoF 仿真：普通行走、上台阶、下台阶、官方舞蹈；高速行走作为附加项。29DoF 指 12 腿 + 3 腰 + 14 臂，不含手指或灵巧手。

不要重新做仓库调研。先完整阅读同目录 `00`–`05`，使用其中固定提交、下载 URL、SHA-256、文件路径和参数直接实施。新增综合任务见 `05_continuous_mission.md`：一个场景内走路、跨越 3.5 cm 台阶、继续走路、12 秒官方舞蹈，不使用多窗口 `showcase` 替代。已提供修改后的源码覆盖文件和任务场景，不必重新实现状态机。

## 首选环境

先执行：

```bash
uname -s
uname -m
cat /etc/os-release
echo "${DISPLAY:-}"
```

如果现有环境是带图形桌面的 Ubuntu 22.04 Linux：直接使用它，创建 `/workspace`、`/logs`，跳过 Docker/noVNC。`aarch64` 使用 ARM 依赖，`x86_64` 使用 x64 依赖。

只有现有 Linux 不是 Ubuntu 22.04 或没有可用 GUI 时，才走 `01_macos_environment.md` 的 Docker 备选。

## 必须按顺序完成

1. 记录 Linux 发行版、架构、OpenGL renderer。
2. 安装 `01` 中列出的 apt 依赖；不要安装训练栈、CUDA、ROS 或 Conda。
3. 克隆并 detached checkout：
   - `unitree_sdk2@9754cd153af3da471b0fe5f3aa535e426fb11db3`
   - `unitree_mujoco@4134cb5dc7ff1ba7f484deda48b5274b58694519`
   - `unitree_rl_lab@4960b84732b0c2ec593dccbfe963fda1bcd7b1e3`
   - `unitree_rl_mjlab@1425b15f73bd4095f0df53709d7c389c3eb9e790`
4. 下载 MuJoCo 3.3.6 对应 Linux 架构包并校验 SHA-256。
5. 若为 `aarch64`，给 RL Lab 补官方 ONNX Runtime 1.22.0 aarch64 包并校验 SHA-256。
6. 校验 `00` 中五个官方策略文件 hash。
7. 严格按 `03_source_change_spec.md` 修改三个仓库；不改模型、策略或关节映射。
8. 按 `unitree_sdk2 → unitree_mujoco → unitree_rl_lab controller → unitree_rl_mjlab controller` 顺序编译。
9. 用 `file`、`ldd`、`--help` 做静态验收；任何 `not found` 都先修复。
10. 按 `04` 逐项手动运行 walk、stairs、downstairs、dance，再运行 fast；每项使用新的仿真器进程和日志。
11. 检查吊带在仿真时间 6 s 开始 ramp、10 s 完成、10.2 s 完全释放。
12. 报告验收证据，不只报告“窗口打开了”。
13. 按 `05` 运行连续任务，记录从 `WALK_IN` 到 `COMPLETE` 的连续轨迹、台阶脚接触、舞蹈时长和最终站稳。此任务只启动一个 MjLab 控制器。

## 不得偏离的约束

- 只使用 `g1_29dof.xml` 及本文定义的平地、上楼、下楼、mission scene；无 hand/finger DoF。
- 仿真器固定 `-n lo -i 1 -t 1`。
- 自动控制器固定 `--simulation-only --network lo --domain-id 1`。
- 不配置真实机器人 `192.168.123.*`，不使用物理网卡。
- 不用 `unitree_rl_gym` 的 12-action G1 checkpoint。
- 不把 0.70 m/s 写成“跑步”。
- 不把本地上下台阶写成“宇树官方台阶专用策略”。
- 不把综合任务的低台阶跨越写成独立跳跃能力；默认 3.5 cm 台阶和 12 秒舞蹈，其他参数需重新验收。
- 不制作挥手/打招呼；本范围没有独立官方资产。
- 不读取或提交 `local_unix.txt`、`*_unix.txt`、`.env`。
- 不创建一键安装器；保留分阶段、可审查的命令和改动。
- 不执行 `git reset --hard`、不覆盖未知本地改动、不推送远端，除非用户另行明确要求。

## 完成定义

只有同时满足以下条件才算完成：

- 四个仓库 commit 与文档一致；
- 五个策略 hash 一致；
- 三个 Linux ELF 二进制架构正确，`ldd` 无缺失；
- CLI 负向安全测试能拒绝非 loopback/domain 1 的自动运行；
- walk：释放吊带后继续向 +x 行走并保持直立；
- stairs：跨越四级、骨盆高度增加约 0.14 m 并到达平台；
- downstairs：吊带释放后才进入第一级，跨越四次 3.5 cm 下降，最终基座高度下降约 0.14–0.15 m 并保持直立；
- dance：加载 `dance1_subject2` 三件资产，吊带释放后继续完成动作；
- fast：明显快于 walk，并如实记录没有稳定 flight phase；
- 五组 sim/controller 日志保存在 `/logs`；
- 综合任务另存一组日志，时间不回退、台阶接触晚于吊带解除、12 秒舞蹈完成且最后站稳；
- 给用户报告实际架构、命令、日志路径、关键 telemetry 和仍存在的限制。

若某一步失败，优先查 `04` 的故障表。只有固定 URL 已失效或固定提交不可取得时才需要额外搜索；搜索时只使用官方 Unitree、MuJoCo、Microsoft ONNX Runtime 来源。

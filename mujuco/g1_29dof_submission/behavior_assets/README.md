# 行为资产与源码覆盖集

本目录按上游仓库的相对路径保存五项独立演示及单场景连续任务需要的策略、配置和本地已验证源码覆盖文件。它不是完整源码仓库，不能单独编译。

| 仓库目录 | 覆盖能力 | 固定提交 |
|---|---|---|
| `unitree_rl_lab` | 正常走步、下楼梯 | `4960b84732b0c2ec593dccbfe963fda1bcd7b1e3` |
| `unitree_rl_mjlab` | 快走、上楼梯、`dance1_subject2` 跳舞、连续 mission | `1425b15f73bd4095f0df53709d7c389c3eb9e790` |
| `unitree_mujoco` | 仿真吊带自动卸载/释放、遥测与安全参数 | `4134cb5dc7ff1ba7f484deda48b5274b58694519` |

要运行时，先克隆三个固定提交，再将本目录中每个仓库目录里的文件复制到相应仓库根目录，保持相对路径不变。随后按项目根目录 `docs/02_build_from_source.md` 至 `docs/04_run_acceptance_troubleshooting.md` 操作。

连续任务另外阅读 `docs/05_continuous_mission.md`。新场景 `scene_29dof_mission.xml` 在提交包根目录，须放入上游 `unitree_mujoco/unitree_robots/g1/`。控制器新增的 `ContinuousDemo.h` 已包含在本覆盖集中；默认流程共享一个 MuJoCo 世界和一个控制器。

不要提交或部署这里没有收录的 `build/`、`log/`、本机账号密码文件或 x86 专用编译产物。目标 Linux 的 CPU 架构可能不同，控制器必须在目标机重新构建。

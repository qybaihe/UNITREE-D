# G1 29-DoF MuJoCo 提交包

这是一个面向宇树 G1 大众款 29 自由度版本的提交目录：保留橡胶手外形，但不包含灵巧手/手指自由度。模型和场景本身自包含；另外收录了五项独立演示及单场景连续任务所需的官方策略资产和本地已验证源码覆盖文件。

## 演示对应表

| 能力 | 主场景 | 控制器/策略 | 指令 |
|---|---|---|---|
| 正常走步 | `scene_29dof.xml` | RL Lab 29-DoF velocity | `cmd_x=0.35 m/s`，10 秒 |
| 快走 | `scene_29dof.xml` | MjLab 29-DoF velocity | `cmd_x=0.70 m/s`，10 秒 |
| 上楼梯 | `scene_29dof_stairs.xml` | MjLab 29-DoF velocity | `cmd_x=0.70 m/s`，10 秒 |
| 下楼梯 | `scene_29dof_downstairs.xml` | RL Lab 29-DoF velocity | `cmd_x=0.35 m/s`，12 秒 |
| 跳舞 | `scene_29dof.xml` | MjLab `dance1_subject2` mimic | `auto-state=dance`，18 秒 |
| 连续综合任务 | `scene_29dof_mission.xml` | 同一个 MjLab 控制器，velocity → mimic → velocity | `auto-state=mission`，`duration=12` 为舞蹈片段长度 |

这里的 `0.70 m/s` 应表述为“快走/高速行走”，不能写成跑步；本地验收没有观察到明确腾空相。上下楼梯是官方通用行走策略在本项目台阶几何上的复现，不是宇树官方发布的楼梯专用策略。

## 提交哪个文件

如果比赛要求“提交 MuJoCo 文件”或允许提交 ZIP，请直接压缩并提交整个 `g1_29dof_submission` 目录。不要只压缩单个 XML；`g1_29dof.xml` 会按相对路径读取 `meshes/*.STL`。

- `scene_29dof.xml`：平地场景，供行走、高速行走和跳舞使用。
- `scene_29dof_stairs.xml`：上台阶场景。
- `scene_29dof_downstairs.xml`：下楼梯场景。
- `scene_29dof_mission.xml`：连续任务场景；走路 → 单级台阶跨越 → 走路 → 12 秒官方舞蹈。
- `g1_29dof.xml`：G1 29-DoF 本体模型，被以上四个场景引用。
- `meshes/`：该模型实际引用的 36 个 STL 网格，必须保留目录结构和文件名大小写。
- `behavior_assets/unitree_rl_lab/`：正常走步和下楼梯使用的 velocity 策略，以及本地已验证的控制器覆盖文件。
- `behavior_assets/unitree_rl_mjlab/`：快走、上楼梯和跳舞所用策略，以及本地已验证的控制器覆盖文件。
- `behavior_assets/unitree_mujoco/`：吊带自动释放、遥测和安全参数所需的本地仿真器覆盖文件。
- `LICENSE-unitree_mujoco`：上游 `unitree_mujoco` 许可证。

如果网页只允许选择一个主 XML，则按项目选择对应的 `scene_*.xml`；但若平台不会自动接收外部依赖，仍需向主办方确认是否应改交整个 ZIP。

## 本地快速校验

在该目录中执行：

```bash
python3 -m pip install mujoco
python3 -m mujoco.viewer --mjcf scene_29dof.xml
python3 -m mujoco.viewer --mjcf scene_29dof_stairs.xml
python3 -m mujoco.viewer --mjcf scene_29dof_downstairs.xml
python3 -m mujoco.viewer --mjcf scene_29dof_mission.xml
```

四个场景都能载入即说明模型和网格依赖齐全。关闭一个查看器后再启动下一个。Python viewer 只验证模型能加载，不会自动运行动作策略。

## 策略资产必须成组保留

- RL Lab velocity：`behavior_assets/unitree_rl_lab/deploy/robots/g1_29dof/config/policy/velocity/v0/`。
- MjLab velocity：`behavior_assets/unitree_rl_mjlab/deploy/robots/g1/config/policy/velocity/v0/`。
- MjLab 舞蹈：`behavior_assets/unitree_rl_mjlab/deploy/robots/g1/config/policy/mimic/dance1_subject2/`。

舞蹈目录中的 `policy.onnx`、`policy.onnx.data`、`deploy.yaml` 和 `dance1_subject2.npz` 四个文件缺一不可。

## 运行范围说明

新增连续任务的源码入口是 `behavior_assets/unitree_rl_mjlab/deploy/robots/g1/include/ContinuousDemo.h`；精确步骤、阶段条件和本机日志证据见 [`05_continuous_mission.md`](../../docs/05_continuous_mission.md)。台阶高 3.5 cm，动作是登上并跨下，不声称可控腾空跳跃；整段不重置机器人。综合任务不会新下载或训练模型。

行为不是写在 MuJoCo 场景 XML 里的；XML 负责机器人和地形，ONNX/NPZ 与控制器负责动作。`behavior_assets` 是按上游相对路径整理的资产和源码覆盖集，不是三个官方仓库的完整副本，也不包含 Linux SDK、DDS、ONNX Runtime 或编译产物。若比赛只收“MuJoCo 文件/ZIP”，提交整个本目录即可；若还要现场运行，请克隆下列固定版本、将对应覆盖文件放回同一路径，然后严格按仓库根目录 `docs/02_build_from_source.md`、`docs/03_source_change_spec.md` 和 `docs/04_run_acceptance_troubleshooting.md` 构建及运行。

固定版本：

- `unitree_mujoco`：<https://github.com/unitreerobotics/unitree_mujoco>，`4134cb5dc7ff1ba7f484deda48b5274b58694519`。
- `unitree_rl_lab`：<https://github.com/unitreerobotics/unitree_rl_lab>，`4960b84732b0c2ec593dccbfe963fda1bcd7b1e3`。
- `unitree_rl_mjlab`：<https://github.com/unitreerobotics/unitree_rl_mjlab>，`1425b15f73bd4095f0df53709d7c389c3eb9e790`。

上、下台阶场景是在官方 29-DoF 模型基础上为本项目增加的环境文件。各上游许可证已随对应资产保存。

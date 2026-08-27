# 资产同步台账

本策划案是汇总侧的唯一事实源；`qybaihe/UNITREE-D` 的 `draft` 分支是同伴侧的唯一事实源。
两边不互相编辑对方的文件，只在这里记录同步点。

---

## 当前同步基线

| 项 | 值 |
|---|---|
| 仓库 | `https://github.com/qybaihe/UNITREE-D.git` |
| 分支 | `draft` |
| commit | `fa1835b`（`mujuco/g1_29dof_submission` 提交集） |
| 提交信息 | `mujucoo docs` |
| 提交时间 | 2026-08-27 |
| 同步时间 | 2026-08-27 |
| `main` 当时位置 | `4655640` （`Merge VentureD G1 promotional media package`） |

`draft` 领先 `main` 四个提交：

```
fa1835b mujucoo docs        # mujuco/g1_29dof_submission/ 自包含模型与资产提交集
cb5d062 sandbox custom      # custom/ 的定位方案 + 验收清单
cc9c805 audio custom        # custom/ 的语音方案 + 三份模板
50eb118 add downstairs      # 下台阶场景与验收
```

## 逐文件校验码（`git ls-tree -r origin/draft custom/`）

| blob | 文件 | 已吃进策划案 |
|---|---|---|
| `002545c085be34dea82203ec459c09b8c2943e84` | `custom/ACCEPTANCE_CHECKLIST.md` | 7.2（分级验收口径） |
| `cb05240ba7d05517e38e8bada43eed9879099e10` | `custom/G1_EDU_SANDTABLE_LOCALIZATION_PLAN.md` | 7.2 |
| `9a67ec6b3f95fdf186d6344a30513e97c3495803` | `custom/G1_MIMO_VOICE_DEVELOPMENT_CN.md` | 7.3 |
| `6c7481e163d29ce6cd9bd9f0e7127a368c1ddd10` | `custom/README.md` | 7.2（边界条款） |
| `9d266025967b89690633c804bc08189cf8e9a5f9` | `custom/course_parameters.template.yaml` | 7.2 → `venue.yaml` 规范 |
| `52bfd3e616d9a22e32317412d96e342338a02141` | `custom/robot_and_service_inventory.template.yaml` | 7.2 → P0 配置实测报告 |
| `f45fda6a658f910174ffce074ba2700fd22011dd` | `custom/telemetry_message.schema.json` | 7.2 → 数字孪生数据契约 |

同批还改了 `README.md`、`docs/00_verified_baseline.md`、`docs/02_build_from_source.md`、
`docs/03_source_change_spec.md`、`docs/04_run_acceptance_troubleshooting.md`、`docs/AI_HANDOFF.md`，
内容都是把"四个演示"扩成"五个演示"（新增下台阶）。

## 本地已复现的部分

| 能力 | 来源 | 本机复现结果 |
|---|---|---|
| 下台阶 | `docs/03_source_change_spec.md` §A5 的 `scene_29dof_downstairs.xml` | ✅ 143/143 直立，骨盆 0.783 → 0.648 m，净降 0.135 m，偏航 −45.6° |

`fa1835b` 之后不必再从文档里抠 XML —— `mujuco/g1_29dof_submission/` 已是自包含文件集
（29DoF 模型 + 36 个 STL + 三个场景 + 五项演示策略 + 两个控制器的已验证源码覆盖文件 + 上游许可证，
共 71 个文件 / 34 MB），已整体收进交付包 `03_仿真资产/g1_29dof_submission/`。
其中四个与我方重合的权重 SHA-256 逐字节一致。

场景文件已按规格装进本机容器：
`g1-mujoco-dev:/workspace/unitree_mujoco/unitree_robots/g1/scene_29dof_downstairs.xml`

复现命令（RL Lab velocity，`0.35 m/s`）：

```bash
docker exec -u unitree -e DISPLAY=:99 -e LIBGL_ALWAYS_SOFTWARE=1 \
  -e XDG_RUNTIME_DIR=/tmp/runtime-unitree g1-mujoco-dev bash -lc '
cd /workspace/unitree_mujoco/simulate/build
./unitree_mujoco -i 1 -n lo -r g1 -s scene_29dof_downstairs.xml -t 1 -e 1 \
  --band_length 0.5 --band_target_length 2.1 --band_ramp_start 6.0 \
  --band_ramp_duration 4.0 --auto_release_band 10.2 --telemetry_interval 0.1 \
  > /logs/ds_sim.log 2>&1 &
cd /workspace/unitree_rl_lab/deploy/robots/g1_29dof/build
./g1_ctrl --simulation-only --network lo --domain-id 1 --auto-state velocity \
  --cmd-x 0.35 --cmd-y 0 --cmd-yaw 0 --duration 20'
```

## 未合流的分歧

| # | 分歧 | 我方 | 同伴 | 处理 |
|---|---|---|---|---|
| 1 | 语音路线 | 离线 sherpa-onnx + CosyVoice | 云端 Xiaomi MiMo V2.5 两模型链路 | 写进待拍板 5；建议并存分工，见策划案 7.3 |
| 2 | 数字沙盘工程归属 | `sandbox3d` 升级为数字孪生大屏 | 独立的只读定位工程 | 写进待拍板 6；建议合并 |

## 下次怎么同步

```bash
cd UNITREE-D
git fetch origin
git log --oneline main..origin/draft          # 看增量提交
git diff --stat fa1835b..origin/draft            # 与本台账基线的差异
```

三条规矩：

1. **验证优先于抄录。** 同伴给出规格的能力，先在本机复现拿到自己的实测数据，再写进策划案第六节；不直接引用未复现的数字。
2. **冲突显式记录。** 路线分歧写进待拍板事项和本文件，不在文档里悄悄二选一。
3. **更新本文件的 commit 与 blob 列表**，否则下次无法判断增量。

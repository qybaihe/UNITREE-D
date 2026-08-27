# 03｜逐仓库、逐文件源码改造规格

本章是目标 Mac AI 的实施合同。所有路径都相对对应官方仓库根目录，前提是已经 checkout 到 `00_verified_baseline.md` 的固定提交。

目标不是改策略，而是补齐四件事：

1. 无手柄时可通过 CLI 给固定速度指令并切换 FSM；
2. 自动播放只能在 loopback/domain 1 的纯仿真安全条件下运行；
3. 吊带能逐渐卸载、自动释放，并输出可验收 telemetry；
4. CMake 能在 Linux amd64 与 Linux arm64 上找到正确 SDK/ONNX Runtime。

不要改任何 ONNX/NPZ、官方 G1 MJCF、mesh、训练参数或关节映射。

## A. `unitree_mujoco`

固定提交：`4134cb5dc7ff1ba7f484deda48b5274b58694519`

最终只允许修改/新增：

```text
M simulate/config.yaml
M simulate/src/param.h
M simulate/src/main.cc
A unitree_robots/g1/scene_29dof_stairs.xml
A unitree_robots/g1/scene_29dof_downstairs.xml
```

### A1. `simulate/config.yaml`

把默认模型与通信配置改为：

```yaml
robot: "g1"
robot_scene: "scene_29dof.xml"

domain_id: 1
interface: "lo"
idl_type: 1

use_joystick: 0
joystick_type: "xbox"
joystick_device: "/dev/input/js0"
joystick_bits: 16

print_scene_information: 1
enable_elastic_band: 1
```

`idl_type: 1` 对应 `unitree_hg`，29 个 actuator 不能使用容量只有 20 的 `unitree_go` IDL。

### A2. `simulate/src/param.h`

增加头文件：

```cpp
#include <cmath>
```

在 `SimulationConfig` 的 `enable_elastic_band` / `band_attached_link` 后增加：

```cpp
double band_length = 0.0;
double band_target_length = -1.0;
double band_ramp_start = 0.0;
double band_ramp_duration = 0.0;
double auto_release_band_after = 0.0;
double telemetry_interval = 0.0;
```

在 `helper()` 的 `desc.add_options()` 增加：

```cpp
("elastic_band,e", po::value<int>(&config.enable_elastic_band),
  "Elastic band: 0 disabled, 1 enabled")
("band_length", po::value<double>(&config.band_length),
  "Elastic band rest length in meters")
("band_target_length", po::value<double>(&config.band_target_length),
  "Final band rest length for gradual load transfer; -1 disables ramp")
("band_ramp_start", po::value<double>(&config.band_ramp_start),
  "Simulation time to begin the band-length ramp")
("band_ramp_duration", po::value<double>(&config.band_ramp_duration),
  "Band-length ramp duration in simulation seconds")
("auto_release_band", po::value<double>(&config.auto_release_band_after),
  "Disable the elastic band after N simulation seconds")
("telemetry_interval", po::value<double>(&config.telemetry_interval),
  "Print base pose/velocity every N simulation seconds")
```

`po::notify(vm)` 后必须验证：

- `elastic_band` 只能为 0 或 1；
- `band_length >= 0` 且 finite；
- `band_target_length >= -1` 且 finite；`-1` 表示禁用 ramp；
- `band_ramp_start >= 0`、`band_ramp_duration >= 0`；
- `auto_release_band_after >= 0`、`telemetry_interval >= 0`；
- 所有 double 都必须 `std::isfinite`；
- 同时启用 ramp 和 auto release 时，release 时间不能早于 `ramp_start + ramp_duration`。

不满足时抛 `boost::program_options` 的 validation/error，让调用者以非零状态退出。

### A3. `simulate/src/main.cc`：CLI、吊带与 telemetry

增加头文件：

```cpp
#include <algorithm>
#include <iomanip>
```

在 `PhysicsLoop()` 的同步变量旁增加：

```cpp
double next_telemetry_time = 0.0;
bool band_ramp_started = false;
bool band_ramp_completed = false;
```

在物理 while-step 内、原有 `elastic_band.Advance()` 之前实现以下顺序：

1. 当吊带仍启用、`band_target_length >= 0` 且 `d->time >= band_ramp_start` 时开始 ramp。
2. 进度为：

   ```cpp
   const double ramp_progress = config.band_ramp_duration > 0.0
       ? std::clamp(
           (d->time - config.band_ramp_start) / config.band_ramp_duration,
           0.0,
           1.0)
       : 1.0;
   ```

3. 每步更新：

   ```cpp
   elastic_band.length_ = config.band_length
       + ramp_progress * (config.band_target_length - config.band_length);
   ```

4. ramp 首次开始和首次完成各打印一次带仿真时间的消息。
5. 当 `auto_release_band_after > 0` 且 `d->time` 达到该值：
   - `elastic_band.enable_ = false`；
   - 把 `d->xfrc_applied[band_attached_link + 0..2]` 清零；
   - 只打印一次 release 消息。
6. 只有吊带仍启用时才继续调用 `elastic_band.Advance()` 并写三维力。

原代码已在 DDS bridge 初始化时执行：

```cpp
param::config.band_attached_link = 6 * body_id;
```

所以这里的 `band_attached_link + axis` 是 `xfrc_applied` 的正确线性索引，不要再乘一次 6。

在每次 `mj_step(m, d)` 后加入 telemetry。采样条件：

```cpp
config.telemetry_interval > 0.0 && d->time >= next_telemetry_time
```

实现要求：

- 用 `mj_name2id(m, mjOBJ_BODY, "left_ankle_roll_link")` 和右侧同名 body 找两只脚；
- 遍历 `d->ncon`，通过 `m->geom_bodyid[contact.geom1/geom2]` 判断左右脚是否参与任一 contact；
- 每行输出固定前缀 `[telemetry]`，随后依次输出：
  `t x y z qw qx qy qz vx vy vz left_contact right_contact`；
- 浮点使用 `std::fixed << std::setprecision(4)`；
- 接触值输出 0/1；
- 采样后设置 `next_telemetry_time = d->time + telemetry_interval`。

建议输出格式严格保持：

```text
[telemetry] t=... x=... y=... z=... qw=... qx=... qy=... qz=... vx=... vy=... vz=... left_contact=0|1 right_contact=0|1
```

在 `user_key_cb()` 中，按 9 关闭吊带时也要清零三维 `xfrc_applied`，避免关闭标志后残留上一帧外力。

在 `main()` 中：

```cpp
param::config.load_from_yaml(...);
param::helper(argc, argv);
elastic_band.length_ = param::config.band_length;
```

赋值必须在命令行解析之后，否则 CLI 的 `--band_length` 不生效。

### A4. 新增 `unitree_robots/g1/scene_29dof_stairs.xml`

文件内容固定如下：

```xml
<mujoco model="g1_29dof conservative stairs scene">
  <include file="g1_29dof.xml"/>

  <statistic center="2.2 0 0.65" extent="4.2"/>

  <visual>
    <headlight diffuse="0.6 0.6 0.6" ambient="0.3 0.3 0.3" specular="0 0 0"/>
    <rgba haze="0.15 0.25 0.35 1"/>
    <global azimuth="-125" elevation="-18"/>
  </visual>

  <asset>
    <texture type="skybox" builtin="gradient" rgb1="0.3 0.5 0.7" rgb2="0 0 0"
      width="512" height="3072"/>
    <texture type="2d" name="groundplane" builtin="checker" mark="edge"
      rgb1="0.2 0.3 0.4" rgb2="0.1 0.2 0.3" markrgb="0.8 0.8 0.8"
      width="300" height="300"/>
    <material name="groundplane" texture="groundplane" texuniform="true"
      texrepeat="5 5" reflectance="0.2"/>
    <material name="stair_a" rgba="0.18 0.55 0.78 1"/>
    <material name="stair_b" rgba="0.10 0.38 0.62 1"/>
  </asset>

  <worldbody>
    <light pos="2 0 3" dir="0 0 -1" directional="true"/>
    <geom name="floor" size="0 0 0.05" type="plane" material="groundplane"/>

    <!-- Four 3.5 cm rises, 45 cm treads, 5 m wide; total rise 14 cm. -->
    <geom name="stair_1" type="box" pos="1.425 0 0.0175" size="0.225 2.5 0.0175"
      material="stair_a" friction="0.9 0.005 0.0001"/>
    <geom name="stair_2" type="box" pos="1.875 0 0.0350" size="0.225 2.5 0.0350"
      material="stair_b" friction="0.9 0.005 0.0001"/>
    <geom name="stair_3" type="box" pos="2.325 0 0.0525" size="0.225 2.5 0.0525"
      material="stair_a" friction="0.9 0.005 0.0001"/>
    <geom name="stair_landing" type="box" pos="3.775 0 0.0700" size="1.225 2.5 0.0700"
      material="stair_b" friction="0.9 0.005 0.0001"/>
  </worldbody>
</mujoco>
```

MuJoCo box 的 `size` 是 half-size，因此前三个 box 的实际踏面深度是 45 cm，高度分别形成 3.5/7/10.5 cm；最后 landing 顶面为 14 cm，总共四次 3.5 cm 上升。

### A5. 新增 `unitree_robots/g1/scene_29dof_downstairs.xml`

下楼场景不能简单抬高官方 G1 初始根节点。保持机器人初始脚底标高为 `z=0`，用顶面为 0 的上层平台承托机器人，把无限下层地面放在 `z=-0.14`，中间插入三个箱体踏面，即可在完全不改 `g1_29dof.xml` 的情况下形成四次 3.5 cm 下降。

第一级入口放在 `x=1.50 m`，让 `0.35 m/s` 的普通行走策略在吊带 10.2 秒完全释放之后才到达台阶。文件内容固定如下：

```xml
<mujoco model="g1_29dof conservative downstairs scene">
  <include file="g1_29dof.xml"/>

  <statistic center="2.0 0 0.55" extent="4.2"/>

  <visual>
    <headlight diffuse="0.6 0.6 0.6" ambient="0.3 0.3 0.3" specular="0 0 0"/>
    <rgba haze="0.15 0.25 0.35 1"/>
    <global azimuth="-125" elevation="-18"/>
  </visual>

  <asset>
    <texture type="skybox" builtin="gradient" rgb1="0.3 0.5 0.7" rgb2="0 0 0"
      width="512" height="3072"/>
    <texture type="2d" name="groundplane" builtin="checker" mark="edge"
      rgb1="0.2 0.3 0.4" rgb2="0.1 0.2 0.3" markrgb="0.8 0.8 0.8"
      width="300" height="300"/>
    <material name="groundplane" texture="groundplane" texuniform="true"
      texrepeat="5 5" reflectance="0.2"/>
    <material name="upper_landing" rgba="0.10 0.38 0.62 1"/>
    <material name="stair_a" rgba="0.18 0.55 0.78 1"/>
    <material name="stair_b" rgba="0.10 0.38 0.62 1"/>
  </asset>

  <worldbody>
    <light pos="2 0 3" dir="0 0 -1" directional="true"/>

    <!-- Keep stock G1 at z=0; put the lower floor 14 cm below it. -->
    <geom name="lower_floor" type="plane" pos="0 0 -0.14" size="0 0 0.05"
      material="groundplane"/>

    <geom name="upper_platform" type="box" pos="-0.75 0 -0.0700" size="2.25 2.5 0.0700"
      material="upper_landing" friction="0.9 0.005 0.0001"/>

    <!-- Four 3.5 cm drops, 45 cm treads, 5 m wide; total descent 14 cm. -->
    <geom name="down_stair_1" type="box" pos="1.725 0 -0.0875" size="0.225 2.5 0.0525"
      material="stair_a" friction="0.9 0.005 0.0001"/>
    <geom name="down_stair_2" type="box" pos="2.175 0 -0.1050" size="0.225 2.5 0.0350"
      material="stair_b" friction="0.9 0.005 0.0001"/>
    <geom name="down_stair_3" type="box" pos="2.625 0 -0.1225" size="0.225 2.5 0.0175"
      material="stair_a" friction="0.9 0.005 0.0001"/>
  </worldbody>
</mujoco>
```

几何边界和顶面标高：

| 区间起点 | 区间终点 | 顶面 z |
|---:|---:|---:|
| 上层平台左侧 | `1.50` | `0.000` |
| `1.50` | `1.95` | `-0.035` |
| `1.95` | `2.40` | `-0.070` |
| `2.40` | `2.85` | `-0.105` |
| `2.85` | 下层无限地面 | `-0.140` |

这仍是“官方通用行走策略 + 本地下楼场景”，不是官方下楼专用策略。

## B. 两个控制器仓库的共同改造

共同文件：

```text
deploy/include/FSM/CtrlFSM.h
deploy/include/isaaclab/devices/keyboard/keyboard.h
deploy/include/isaaclab/envs/mdp/observations/observations.h
deploy/include/param.h
```

RL Lab 固定提交：`4960b84732b0c2ec593dccbfe963fda1bcd7b1e3`

MjLab 固定提交：`1425b15f73bd4095f0df53709d7c389c3eb9e790`

### B1. `CtrlFSM.h`：可编程状态切换和析构顺序

增加：

```cpp
#include <atomic>
```

公共方法：

```cpp
void request_state(int state_id)
{
    requested_state_.store(state_id);
}
```

私有成员：

```cpp
std::atomic<int> requested_state_ {0};
```

在 FSM 每周期“检查注册 transition”之前先消费自动请求：

```cpp
int nextStateMode = requested_state_.exchange(0);
for(int i(0); nextStateMode == 0 && i < currentState->registered_checks.size(); i++)
{
    // 保留上游原有检查体
}
```

这样 CLI 请求优先于该周期的手柄检查，但没有请求时完全保留上游交互方式。

析构函数顺序必须是：

```cpp
fsm_thread_.reset();
if(currentState) {
    currentState->exit();
}
states.clear();
currentState.reset();
```

重点是先停止/等待 1 kHz FSM thread，再释放它仍会访问的 state，防止有限时长演示退出时偶发 use-after-free/segfault。

### B2. `keyboard.h`：等待读线程退出

原析构只改 flag 而不 join。修改为先停止线程，再 `join()`，最后恢复终端设置。

RL Lab 版本：

```cpp
_thread_running = false;
_running = false;
if (_readThread.joinable()) {
  _readThread.join();
}
_pauseKey();
```

MjLab 版本保持它自身成员定义，使用：

```cpp
_thread_running = false;
_pauseKey();
if (_readThread.joinable()) {
  _readThread.join();
}
```

不要盲目给 MjLab 写不存在的成员；以固定提交类定义为准。

### B3. `observations.h`：固定速度指令

增加：

```cpp
#include "param.h"
```

在 `REGISTER_OBSERVATION(velocity_commands)` 中保留上游 range clamp，但把来源改成二选一：

```cpp
if(param::use_fixed_velocity_command) {
    obs[0] = std::clamp(param::fixed_velocity_command[0],
                        cfg["lin_vel_x"][0].as<float>(),
                        cfg["lin_vel_x"][1].as<float>());
    obs[1] = std::clamp(param::fixed_velocity_command[1],
                        cfg["lin_vel_y"][0].as<float>(),
                        cfg["lin_vel_y"][1].as<float>());
    obs[2] = std::clamp(param::fixed_velocity_command[2],
                        cfg["ang_vel_z"][0].as<float>(),
                        cfg["ang_vel_z"][1].as<float>());
} else {
    auto & joystick = env->robot->data.joystick;
    obs[0] = std::clamp(joystick->ly(), ...);
    obs[1] = std::clamp(-joystick->lx(), ...);
    obs[2] = std::clamp(-joystick->rx(), ...);
}
```

只有 `auto_state == "velocity"` 时启用固定值。舞蹈仍使用 mimic reference，不把速度命令硬塞进舞蹈状态。

### B4. `param.h`：自动演示 CLI 和安全门

增加：

```cpp
#include <array>
#include <cmath>
```

在 `namespace param` 的全局 inline 参数区增加：

```cpp
inline int domain_id = 1;
inline bool simulation_only = false;
inline std::string auto_state;
inline std::array<float, 3> fixed_velocity_command {0.0f, 0.0f, 0.0f};
inline bool use_fixed_velocity_command = false;
inline double auto_duration = 0.0;
```

把 `network` 默认值从空字符串改为 `lo`，并增加：

```text
--domain-id int       default 1
--simulation-only     bool switch, default false
--auto-state string   default empty
--cmd-x float         default 0
--cmd-y float         default 0
--cmd-yaw float       default 0
--duration double     default 0; 0 means until interrupted
```

解析后填充上面的全局变量，并设置：

```cpp
use_fixed_velocity_command = auto_state == "velocity";
```

验证规则：

- DDS domain 在 `[0, 232]`；
- duration finite 且 `>= 0`；
- 三个速度值都 finite；
- RL Lab 允许的自动状态：空、`velocity`、`dance102`、`gangnam`；
- MjLab 允许的自动状态：空、`velocity`、`dance`；
- 非空 `auto_state` 必须显式提供 `--simulation-only`；
- 一旦 `simulation_only=true`，network 必须严格等于 `lo` 且 domain 必须严格等于 `1`。

最后两条是不可删除的安全门。错误时抛异常，由各自 `main.cpp` 捕获并返回 2。

## C. `unitree_rl_lab` 专属改造

### C1. `deploy/robots/g1_29dof/CMakeLists.txt`

在 `find_package` 后增加 SDK prefix，并把上游写死的 x64 ONNX Runtime 改为按 Linux 架构选择：

```cmake
set(UNITREE_SDK2_PREFIX "/opt/unitree_robotics" CACHE PATH
    "unitree_sdk2 installation prefix")

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
  set(ONNXRUNTIME_DIR
      "${PROJECT_SOURCE_DIR}/../../thirdparty/onnxruntime-linux-x64-1.22.0")
elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
  set(ONNXRUNTIME_DIR
      "${PROJECT_SOURCE_DIR}/../../thirdparty/onnxruntime-linux-aarch64-1.22.0")
else()
  message(FATAL_ERROR
      "Unsupported Linux architecture for ONNX Runtime: ${CMAKE_SYSTEM_PROCESSOR}")
endif()
```

include 路径必须使用：

```cmake
/usr/include/eigen3
${UNITREE_SDK2_PREFIX}/include
${UNITREE_SDK2_PREFIX}/include/ddscxx
include
${ONNXRUNTIME_DIR}/include
${PROJECT_SOURCE_DIR}/../../include/
```

删除上游的 `/usr/local/include/ddscxx` 和 `/usr/local/include/iceoryx/...` 假设。

链接前增加：

```cmake
link_directories(${UNITREE_SDK2_PREFIX}/lib)
set(CMAKE_BUILD_RPATH
  ${UNITREE_SDK2_PREFIX}/lib
  ${ONNXRUNTIME_DIR}/lib
)
```

ONNX 链接项改为：

```cmake
${ONNXRUNTIME_DIR}/lib/libonnxruntime.so.1.22.0
```

保留 `unitree_sdk2 ddsc ddscxx rt pthread`。本方案在 Linux 容器内构建，`rt` 是正确的；不要为了原生 macOS 去删它。

### C2. `deploy/robots/g1_29dof/main.cpp`

增加：

```cpp
#include <cstdlib>
#include <unordered_map>
```

用 try/catch 包住 `param::helper`：

```cpp
boost::program_options::variables_map vm;
try {
    vm = param::helper(argc, argv);
} catch(const std::exception& error) {
    std::cerr << "Argument error: " << error.what() << std::endl;
    return 2;
}
```

DDS 初始化必须改为：

```cpp
unitree::robot::ChannelFactory::Instance()->Init(
    param::domain_id,
    vm["network"].as<std::string>());
```

在 `fsm->start()` 后实现自动流程：

```cpp
const std::unordered_map<std::string, int> auto_states {
    {"velocity", 3},
    {"dance102", 101},
    {"gangnam", 102}
};
```

仅 `auto_state` 非空时执行：

1. 等待 50 ms；
2. `fsm->request_state(2)` 进入 FixStand；
3. `sleep(4)`，因为此仓库 FixStand 插值约 3 秒，要留余量；
4. 请求上表目标 state；
5. 打印状态和三个固定命令；
6. `duration > 0` 时等待对应墙钟秒数，flush 日志后 `std::_Exit(0)`。

`std::_Exit(0)` 仅用于已被 `--simulation-only` 安全门保护的 one-shot 路径，规避上游 DDS/global thread 退出竞态。正常交互路径仍保留上游循环。

本项目普通行走只调用 `velocity`；`dance102`/`gangnam` 映射保留为官方资产入口，但不属于首次迁移验收。

## D. `unitree_rl_mjlab` 专属改造

### D1. `deploy/robots/g1/CMakeLists.txt`

该仓库上游已经按 `x86_64/aarch64` 选择 ONNX Runtime。保留它，并补：

```cmake
set(UNITREE_SDK2_PREFIX "/opt/unitree_robotics" CACHE PATH
    "unitree_sdk2 installation prefix")
```

对架构条件增加兜底 `else(FATAL_ERROR)`，防止空的 `ONNXRUNTIME_DIR` 静默继续。

include 使用：

```cmake
${UNITREE_SDK2_PREFIX}/include
${UNITREE_SDK2_PREFIX}/include/ddscxx
${ONNXRUNTIME_DIR}/include
```

删除 `/usr/local/include/ddscxx` 与 `/usr/local/include/iceoryx/...`。

增加：

```cmake
link_directories(${UNITREE_SDK2_PREFIX}/lib)
set(CMAKE_BUILD_RPATH
  ${UNITREE_SDK2_PREFIX}/lib
  ${ONNXRUNTIME_DIR}/lib
)
```

保留 `cnpy_lib`、`ZLIB::ZLIB` 和 `${ONNXRUNTIME_DIR}/lib/libonnxruntime.so.1.22.0`。

### D2. `deploy/robots/g1/main.cpp`

CLI 异常处理和 DDS 初始化与 C2 相同。自动状态表是：

```cpp
const std::unordered_map<std::string, int> auto_states {
    {"velocity", 3},
    {"dance", 5}
};
```

流程差异：

- 请求 FixStand state `2` 后等待 `3` 秒；该仓库 FixStand 插值约 2 秒；
- `velocity` 用于高速行走和台阶；
- `dance` state `5` 使用 `dance1_subject2`；
- finite duration 结束同样 flush 后 `std::_Exit(0)`。

## E. 改完后的工作树清单

执行：

```bash
git -C /workspace/unitree_mujoco status --short
git -C /workspace/unitree_rl_lab status --short
git -C /workspace/unitree_rl_mjlab status --short
```

预期源码改动只包含：

```text
unitree_mujoco:
 M simulate/config.yaml
 M simulate/src/main.cc
 M simulate/src/param.h
?? unitree_robots/g1/scene_29dof_stairs.xml
?? unitree_robots/g1/scene_29dof_downstairs.xml

unitree_rl_lab:
 M deploy/include/FSM/CtrlFSM.h
 M deploy/include/isaaclab/devices/keyboard/keyboard.h
 M deploy/include/isaaclab/envs/mdp/observations/observations.h
 M deploy/include/param.h
 M deploy/robots/g1_29dof/CMakeLists.txt
 M deploy/robots/g1_29dof/main.cpp
```

Apple Silicon 还会看到新增的 `deploy/thirdparty/onnxruntime-linux-aarch64-1.22.0/`；这是外部官方依赖，不应误认为策略资产。

```text
unitree_rl_mjlab:
 M deploy/include/FSM/CtrlFSM.h
 M deploy/include/isaaclab/devices/keyboard/keyboard.h
 M deploy/include/isaaclab/envs/mdp/observations/observations.h
 M deploy/include/param.h
 M deploy/robots/g1/CMakeLists.txt
 M deploy/robots/g1/main.cpp
```

不得把运行时 `log/`、`build/` 或 core dump 当源码提交。

## F. 最低源码级自检

```bash
git -C /workspace/unitree_mujoco diff --check
git -C /workspace/unitree_rl_lab diff --check
git -C /workspace/unitree_rl_mjlab diff --check
```

CLI 负向测试必须失败：

```bash
/workspace/unitree_rl_lab/deploy/robots/g1_29dof/build/g1_ctrl \
  --auto-state velocity --network lo --domain-id 1

/workspace/unitree_rl_mjlab/deploy/robots/g1/build/g1_ctrl \
  --simulation-only --auto-state velocity --network eth0 --domain-id 1

/workspace/unitree_rl_mjlab/deploy/robots/g1/build/g1_ctrl \
  --simulation-only --auto-state velocity --network lo --domain-id 0
```

三条都应在建立 DDS 控制循环前以参数错误退出。只有下面组合允许自动状态：

```text
--simulation-only --network lo --domain-id 1
```
